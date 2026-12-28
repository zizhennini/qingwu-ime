#!/usr/bin/env python3
"""Build the Linux runtime dictionaries from the upstream SQLite dictionary.

The upstream project (zhiyi_ime) ships `data/pinyin.dict.db.zip`, a SQLite
database with `dict(text, code, frequency, syllable_ids)` and a `spellings`
table.  Windows builds turn that into a set of proprietary binary indexes via
a much larger Python pipeline (repair, shuangpin expansion, top-n trie...).

For the Linux port we generate a simpler, self-describing format documented in
src/core/dict_format.h:

    qingwu.dict.bin      code = full pinyin spelling, e.g. "nihao"
    qingwu.initials.bin  code = syllable initials,     e.g. "nh"
    qingwu.syllables     newline separated legal syllables

Both .bin files share the same (header, sorted entries, string blob, prefix
table) layout so the C++ side only needs one mmap based reader.  The prefix
table stores the top-16 highest-frequency entries for every wide prefix range;
narrow prefixes are still scanned in place.  All data stays little-endian
fixed width PODs, matching x86_64/aarch64 Linux.
"""

import argparse
import array
import functools
import gzip
import heapq
import json
import os
import re
import sqlite3
import struct
import sys
import tempfile
import zipfile

MAGIC = b"QWDICT02"
VERSION = 2
HEADER_STRUCT = struct.Struct("<8sIIII2I")   # 32 bytes
ENTRY_STRUCT = struct.Struct("<IIiHH")       # 16 bytes
PREFIX_NODE_STRUCT = struct.Struct("<IHH")   # 8 bytes
PREFIX_TOP_K = 16                            # keep in sync with dict_format.h
PREFIX_HEAVY_THRESHOLD = 128                 # keep in sync with dict_format.h
CODE_RE = re.compile(r"[^a-z]")


def load_sqlite(source):
    """Return a path to an on-disk SQLite database, unpacking a zip if needed."""
    if source.lower().endswith(".zip"):
        with zipfile.ZipFile(source) as archive:
            names = [n for n in archive.namelist() if n.endswith(".db")]
            if not names:
                raise SystemExit("no .db file inside %s" % source)
            tmpdir = tempfile.mkdtemp(prefix="qingwu-dict-")
            target = os.path.join(tmpdir, "source.db")
            with open(target, "wb") as out:
                out.write(archive.read(names[0]))
            return target, tmpdir
    return source, None


def clean_code(raw):
    return CODE_RE.sub("", raw.lower())


def is_cjk(ch):
    """True for Han characters, including extension planes and 〇 (U+3007)."""
    cp = ord(ch)
    return (cp == 0x3007 or 0x3400 <= cp <= 0x4DBF or
            0x4E00 <= cp <= 0x9FFF or 0xF900 <= cp <= 0xFAFF or
            0x20000 <= cp <= 0x323AF)


def meaningful(text):
    """Drop empty strings, control characters and pure punctuation/emoji rows."""
    if not text:
        return False
    for ch in text:
        cp = ord(ch)
        if cp < 32 or cp == 127:
            return False
    return any(
        is_cjk(ch) or (ch.isascii() and ch.isalnum())
        for ch in text
    )


# The spellings table also lists single-letter shorthand keys (f, g, i, l,
# r, u, v, ...).  They are not syllables: leaving them in makes the runtime
# splitter and the initials generator treat "gong" as g:o:n:g.
SINGLE_LETTER_SYLLABLES = frozenset("aeomn")


def build_syllable_data(connection):
    rows = connection.execute(
        "SELECT DISTINCT syllable FROM spellings WHERE type = 0 AND syllable != ''"
    ).fetchall()
    syllables = {
        r[0].lower() for r in rows
        if r[0].isalpha() and
        (len(r[0]) > 1 or r[0].lower() in SINGLE_LETTER_SYLLABLES)
    }
    # The upstream spellings table misses a handful of rare but real syllables
    # (rua, cei, fiao, biang, nia, nun).  Every single-character row carries
    # its full spelling in `code`, so use those to complete the syllable set.
    for (raw_code,) in connection.execute(
            "SELECT DISTINCT code FROM dict WHERE length(text) = 1"):
        code = clean_code(raw_code or "")
        if code and len(code) <= 6:
            syllables.add(code)
    # Some builds only have the input column populated; fall back to a small
    # standard syllable list so initials can still be derived.
    if len(syllables) < 100:
        syllables = set(DEFAULT_SYLLABLES)
    return sorted(syllables)


DEFAULT_SYLLABLES = """
a ai an ang ao ba bai ban bang bao bei ben beng bi bian biao bie bin bing bo bu
ca cai can cang cao ce cen ceng cha chai chan chang chao che chen cheng chi chong
chou chu chua chuai chuan chuang chui chun chuo ci cong cou cu cuan cui cun cuo
da dai dan dang dao de dei den deng di dia dian diao die ding diu dong dou du duan
dui dun duo e en er fa fan fang fei fen feng fo fou fu ga gai gan gang gao ge gei
gen geng gong gou gu gua guai guan guang gui gun guo ha hai han hang hao he hei
hen heng hong hou hu hua huai huan huang hui hun huo ji jia jian jiang jiao jie
jin jing jiong jiu ju juan jue jun ka kai kan kang kao ke ken keng kong kou ku kua
kuai kuan kuang kui kun kuo la lai lan lang lao le lei leng li lia lian liang liao
lie lin ling liu long lou lu luan luo lun lv lve ma mai man mang mao me mei men
meng mi mian miao mie min ming miu mo mou mu na nai nan nang nao ne nei nen neng
ni nian niang niao nie nin ning niu nong nou nu nuan nuo nv nve o ou pa pai pan
pang pao pei pen peng pi pian piao pie pin ping po pou pu qi qia qian qiang qiao
qie qin qing qiong qiu qu quan que qun ran rang rao re ren reng ri rong rou ru
ruan rui run ruo sa sai san sang sao se sen seng sha shai shan shang shao she shei
shen sheng shi shou shu shua shuai shuan shuang shui shun shuo si song sou su suan
sui sun suo ta tai tan tang tao te teng ti tian tiao tie ting tong tou tu tuan tui
tun tuo wa wai wan wang wei wen weng wo wu xi xia xian xiang xiao xie xin xing
xiong xiu xu xuan xue xun ya yan yang yao ye yi yin ying yo yong you yu yuan yue
yun za zai zan zang zao ze zei zen zeng zha zhai zhan zhang zhao zhe zhei zhen
zheng zhi zhong zhou zhu zhua zhuai zhuan zhuang zhui zhun zhuo zi zong zou zu
zuan zui zun zuo
""".split()


@functools.lru_cache(maxsize=200000)
def split_syllables(code, syllable_tuple):
    """Longest-match segmentation, used only when syllable_ids is unusable."""
    max_len = max(len(s) for s in syllable_tuple)
    syllables = set(syllable_tuple)
    n = len(code)
    dp = [None] * (n + 1)
    dp[0] = []
    for i in range(n):
        if dp[i] is None:
            continue
        for size in range(min(max_len, n - i), 0, -1):
            piece = code[i:i + size]
            if piece in syllables:
                if dp[i + size] is None:
                    dp[i + size] = dp[i] + [piece]
                break
    return dp[n] if dp[n] else []


def han_count(text):
    return sum(1 for ch in text if is_cjk(ch))


@functools.lru_cache(maxsize=200000)
def segment_into(code, count, syllable_tuple):
    """Segment code into exactly count syllables, or return None.

    Every CJK character is one syllable, so for a pure-CJK word the character
    count is the authoritative syllable count.  This repairs both upstream
    failure modes (bang:o:n:g, tuan).  One-letter syllables are only allowed in
    the permissive retry: "xian" must split as xi:an, never xia:n.
    """
    if count <= 0 or not code:
        return None
    strict = tuple(s for s in syllable_tuple if len(s) > 1)
    for syllables in (strict, syllable_tuple):
        found = _segment_strict(code, count, syllables)
        if found is not None:
            return found
    return None


def _segment_strict(code, count, syllable_tuple):
    max_len = min(max((len(s) for s in syllable_tuple), default=1), len(code))
    syllables = set(syllable_tuple)

    @functools.lru_cache(maxsize=None)
    def solve(pos, left):
        if left == 0:
            return () if pos == len(code) else None
        remaining = len(code) - pos
        if remaining < left or remaining > left * max_len:
            return None
        # Longest piece first: "xian" + count 2 tries xia:n before xi:an, but
        # the single-letter pass is strict-only, so the retry finds xi:an.
        for size in range(min(max_len, remaining), 0, -1):
            piece = code[pos:pos + size]
            if piece in syllables:
                rest = solve(pos + size, left - 1)
                if rest is not None:
                    return (piece,) + rest
        return None

    return solve(0, count)


def initials_of(code, syllable_ids, syllable_tuple, text):
    han = han_count(text)
    if han == 0:
        # Latin words keep only their full spelling; deriving an initials key
        # from an ad-hoc pinyin split would add meaningless abbreviations.
        return ""
    parts = [p for p in syllable_ids.split(":") if p]
    # Upstream syllable_ids are sometimes split at the wrong boundaries.  For
    # pure-CJK words the character count exposes that, so re-derive them from
    # the spelling before building the abbreviation key.
    if han and han == len(text) and len(parts) != han:
        segmented = segment_into(code, han, syllable_tuple)
        if segmented:
            parts = list(segmented)
    if not parts:
        parts = split_syllables(code, syllable_tuple)
    if not parts:
        return ""
    return "".join(p[0] for p in parts if p and p[0].isalpha())


def collect(connection, min_frequency, syllable_tuple, progress):
    seen_main = {}
    seen_initials = {}
    resegmented = 0
    cursor = connection.execute(
        "SELECT text, code, frequency, syllable_ids FROM dict"
    )
    for index, (text, raw_code, frequency, syllable_ids) in enumerate(cursor):
        if progress and index % 250000 == 0:
            print("  scanned %d rows..." % index, file=sys.stderr)
        code = clean_code(raw_code or "")
        if not code or not meaningful(text):
            continue
        single = len(text) == 1
        if not single and (frequency or 0) < min_frequency:
            continue
        freq = int(frequency or 0)
        key = (code, text)
        if seen_main.get(key, -1) < freq:
            seen_main[key] = freq

        parts = [p for p in (syllable_ids or "").split(":") if p]
        initials = initials_of(code, syllable_ids or "", syllable_tuple, text)
        if initials and initials != code:
            if len(parts) != han_count(text) and len(text) == han_count(text):
                resegmented += 1
            ikey = (initials, text)
            if seen_initials.get(ikey, -1) < freq:
                seen_initials[ikey] = freq
    if resegmented:
        print("  re-segmented initials for %d rows" % resegmented,
              file=sys.stderr)
    return seen_main, seen_initials


def load_extra(path, syllable_set):
    """Yield entries from a plain or gzip-compressed supplement.

    Each non-comment line is `text<TAB>pinyin syllables<TAB>frequency`.
    Chinese entries need one syllable per character (used for both the full
    code and the initials key); Latin entries use a single lowercase token and
    intentionally have no initials key.
    """
    if not path:
        return
    opener = gzip.open if path.endswith(".gz") else open
    seen = set()
    with opener(path, "rt", encoding="utf-8-sig") as handle:
        for lineno, raw in enumerate(handle, 1):
            line = raw.rstrip("\r\n")
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            columns = line.split("\t")
            if len(columns) != 3:
                raise SystemExit("%s:%d: expected 3 tab-separated columns" %
                                 (path, lineno))
            text = columns[0].strip()
            reading = columns[1].strip()
            try:
                frequency = int(columns[2].strip())
            except ValueError:
                raise SystemExit("%s:%d: invalid frequency" % (path, lineno))
            if not text or frequency < 0 or not meaningful(text):
                raise SystemExit("%s:%d: invalid text or frequency" %
                                 (path, lineno))
            parts = reading.split()
            han = han_count(text)
            if han:
                if any(not p.isascii() or not p.isalpha() for p in parts):
                    raise SystemExit("%s:%d: invalid pinyin syllable" %
                                     (path, lineno))
                unknown = [p for p in parts if p not in syllable_set]
                if unknown:
                    raise SystemExit("%s:%d: unknown syllable(s): %s" %
                                     (path, lineno, " ".join(unknown)))
                if len(parts) != han:
                    raise SystemExit(
                        "%s:%d: need one syllable per Chinese character" %
                        (path, lineno))
                code = "".join(parts)
                initials = "".join(p[0] for p in parts)
            else:
                if len(parts) != 1:
                    raise SystemExit("%s:%d: Latin entries need one token" %
                                     (path, lineno))
                code = clean_code(parts[0])
                initials = ""
            if not code:
                raise SystemExit("%s:%d: empty code" % (path, lineno))
            key = (code, text)
            if key in seen:
                raise SystemExit("%s:%d: duplicate entry %s" %
                                 (path, lineno, text))
            seen.add(key)
            yield code, text, frequency, initials


def merge_extra(main_entries, initials_entries, extra_entries):
    """Overlay supplement entries, keeping the higher frequency on collisions."""
    added_main = 0
    added_initials = 0
    for code, text, frequency, initials in extra_entries:
        key = (code, text)
        if key not in main_entries:
            added_main += 1
        if main_entries.get(key, -1) < frequency:
            main_entries[key] = frequency
        if initials and initials != code:
            ikey = (initials, text)
            if ikey not in initials_entries:
                added_initials += 1
            if initials_entries.get(ikey, -1) < frequency:
                initials_entries[ikey] = frequency
    return added_main, added_initials


def build_prefix_index(rows):
    """Return sorted (prefix_bytes, top_row_indices) for wide prefixes.

    `rows` are the kept (code, -freq, text, freq) tuples in index order. A
    prefix is stored when its entry range exceeds PREFIX_HEAVY_THRESHOLD; each
    stored node holds the top PREFIX_TOP_K entries by the runtime selection
    order (frequency desc, code asc, text asc). The recursion only descends
    into wide ranges; small child ranges are ranked directly, so the total
    work stays close to one pass over the heavy levels.
    """
    assert PREFIX_HEAVY_THRESHOLD >= PREFIX_TOP_K
    nodes = []
    if not rows:
        return nodes

    def rank_key(index):
        row = rows[index]
        # Match the full-range scan tie rule: highest frequency first, then
        # the earliest code in index order, then text within the same code.
        return (-row[3], row[0], row[2])

    def top_small(lo, hi):
        return heapq.nsmallest(
            PREFIX_TOP_K, range(lo, hi), key=rank_key)

    def build(prefix, prefix_bytes, lo, hi):
        depth = len(prefix)
        own_end = lo
        own_top = []
        while own_end < hi and rows[own_end][0] == prefix:
            if len(own_top) < PREFIX_TOP_K:
                own_top.append(own_end)
            own_end += 1
        candidates = list(own_top)
        i = own_end
        while i < hi:
            ch = rows[i][0][depth]
            j = i + 1
            while j < hi and rows[j][0][depth] == ch:
                j += 1
            if j - i > PREFIX_HEAVY_THRESHOLD:
                candidates.extend(
                    build(prefix + ch, prefix_bytes + ch.encode("ascii"), i, j))
            else:
                candidates.extend(top_small(i, j))
            i = j
        top = heapq.nsmallest(PREFIX_TOP_K, candidates, key=rank_key)
        nodes.append((prefix_bytes, top))
        return top

    n = len(rows)
    i = 0
    while i < n:
        code = rows[i][0]
        if not code:
            i += 1
            continue
        ch = code[0]
        j = i + 1
        while j < n and rows[j][0] and rows[j][0][0] == ch:
            j += 1
        if j - i > PREFIX_HEAVY_THRESHOLD:
            build(ch, ch.encode("ascii"), i, j)
        i = j
    # The recursion appends children before their parents; the runtime binary
    # search needs nodes in lexicographic prefix order.
    nodes.sort(key=lambda item: item[0])
    return nodes


def write_index(path, entries, label):
    """entries: dict (code, text) -> freq -> sorted binary file."""
    ordered = sorted(
        ((code, -freq, text, freq) for (code, text), freq in entries.items()),
        key=lambda row: (row[0], row[1], row[2]),
    )
    blob = bytearray()
    records = []
    rows = []
    previous_code = None
    previous_offset = 0
    previous_len = 0
    for row in ordered:
        code, _neg, text, freq = row
        code_bytes = code.encode("utf-8")
        text_bytes = text.encode("utf-8")
        if code == previous_code:
            code_off, code_len = previous_offset, previous_len
        else:
            code_off = len(blob)
            blob.extend(code_bytes)
            previous_code, previous_offset, previous_len = (
                code, code_off, len(code_bytes)
            )
            code_off, code_len = previous_offset, previous_len
        text_off = len(blob)
        blob.extend(text_bytes)
        if code_len > 65535 or len(text_bytes) > 65535:
            continue
        records.append(
            ENTRY_STRUCT.pack(code_off, text_off, freq, code_len, len(text_bytes))
        )
        rows.append(row)
    ordered = None

    nodes = build_prefix_index(rows)
    key_blob = bytearray()
    node_records = []
    top_indices = []
    for prefix_bytes, top in nodes:
        if len(top) != PREFIX_TOP_K:
            raise RuntimeError("wide prefix node must hold %d entries" %
                               PREFIX_TOP_K)
        node_records.append(
            PREFIX_NODE_STRUCT.pack(len(key_blob), len(prefix_bytes), 0)
        )
        key_blob.extend(prefix_bytes)
        top_indices.extend(top)
    top_array = array.array("I", top_indices)
    if sys.byteorder != "little":
        top_array.byteswap()
    prefix_section = (
        b"".join(node_records) + top_array.tobytes() + bytes(key_blob)
    )

    base_size = (HEADER_STRUCT.size + len(records) * ENTRY_STRUCT.size +
                 len(blob))
    pad = (-base_size) % 8
    header = HEADER_STRUCT.pack(
        MAGIC, VERSION, len(records), len(records) * ENTRY_STRUCT.size,
        len(blob), len(nodes), len(prefix_section),
    )
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "wb") as out:
        out.write(header)
        out.writelines(records)
        out.write(blob)
        if pad:
            out.write(b"\0" * pad)
        out.write(prefix_section)
    total_size = base_size + pad + len(prefix_section)
    print("  %-24s %8d entries %5d prefix nodes  %6.1f MiB" % (
        label, len(records), len(nodes), total_size / 1048576.0), file=sys.stderr)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", required=True,
                        help="pinyin.dict.db.zip or an extracted .db")
    parser.add_argument("--output-dir", required=True)
    parser.add_argument("--min-frequency", type=int, default=0,
                        help="keep multi-character words at/above this weight "
                             "(default 0 keeps every valid word; single "
                             "characters are always kept)")
    parser.add_argument("--extra", action="append", default=[],
                        metavar="TSV[.gz]",
                        help="optional TSV supplement (may be repeated): "
                             "text<TAB>pinyin syllables<TAB>frequency")
    parser.add_argument("--quiet", action="store_true")
    args = parser.parse_args()

    db_path, tmpdir = load_sqlite(args.source)
    try:
        connection = sqlite3.connect(db_path)
        syllables = build_syllable_data(connection)
        print("legal syllables: %d" % len(syllables), file=sys.stderr)
        syllable_tuple = tuple(syllables)
        main_entries, initials_entries = collect(
            connection, args.min_frequency, syllable_tuple, not args.quiet
        )
        syllable_set = set(syllables)
        for extra_path in args.extra:
            added_main, added_initials = merge_extra(
                main_entries, initials_entries,
                load_extra(extra_path, syllable_set),
            )
            print("  extra %s: %d new main, %d new initials" %
                  (os.path.basename(extra_path), added_main, added_initials),
                  file=sys.stderr)
        connection.close()

        out = args.output_dir
        write_index(os.path.join(out, "qingwu.dict.bin"), main_entries,
                    "qingwu.dict.bin")
        write_index(os.path.join(out, "qingwu.initials.bin"), initials_entries,
                    "qingwu.initials.bin")
        with open(os.path.join(out, "qingwu.syllables"), "w", encoding="utf-8") as f:
            f.write("\n".join(syllables) + "\n")
        print("dictionaries written to %s" % out, file=sys.stderr)
    finally:
        if tmpdir:
            import shutil
            shutil.rmtree(tmpdir, ignore_errors=True)
            try:
                os.rmdir(os.path.dirname(db_path))
            except OSError:
                pass


if __name__ == "__main__":
    main()
