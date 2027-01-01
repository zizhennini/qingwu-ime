// Copyright (c) 2026 Qingwu IME contributors.
// GPL-3.0-only.
//
// GNOME Shell 42-44 (legacy imports) pointer bridge for qingwu-pet.
// Wayland has no protocol for a client to query the global pointer position,
// and XWayland's XQueryPointer freezes whenever the cursor is over a native
// Wayland window. This tiny extension runs inside GNOME Shell, where
// global.get_pointer() always has the compositor's real pointer position, and
// exposes it on the session bus for the pet.
const { Gio, GLib } = imports.gi;

const IFACE_XML = `<node>
  <interface name="org.qingwu.Pointer">
    <method name="GetPointer">
      <arg type="i" name="x" direction="out"/>
      <arg type="i" name="y" direction="out"/>
    </method>
  </interface>
</node>`;

let _bus = null;
let _registration = 0;
let _owner = 0;

function init() {}

function _onCall(connection, sender, path, interfaceName, methodName,
                  parameters, invocation) {
    if (methodName !== 'GetPointer') {
        return;
    }
    const pointer = global.get_pointer();
    invocation.return_value(new GLib.Variant('(ii)', [
        Math.round(pointer[0]), Math.round(pointer[1]),
    ]));
}

function enable() {
    _bus = Gio.bus_get_sync(Gio.BusType.SESSION, null);
    const info = Gio.DBusNodeInfo.new_for_xml(IFACE_XML).interfaces[0];
    _registration = _bus.register_object(
        '/org/qingwu/Pointer', info, _onCall, null, null);
    _owner = Gio.bus_own_name_on_connection(
        _bus, 'org.qingwu.Pointer', Gio.BusNameOwnerFlags.NONE, null, null);
}

function disable() {
    if (_owner) {
        Gio.bus_unown_name(_owner);
        _owner = 0;
    }
    if (_bus && _registration) {
        _bus.unregister_object(_registration);
    }
    _registration = 0;
    _bus = null;
}
