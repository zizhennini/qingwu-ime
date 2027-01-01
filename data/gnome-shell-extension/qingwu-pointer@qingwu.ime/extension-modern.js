// Copyright (c) 2026 Qingwu IME contributors.
// GPL-3.0-only.
//
// GNOME Shell 45+ (ES module) pointer bridge for qingwu-pet.
// See extension-legacy.js for the reason this extension exists.
import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';

const IFACE_XML = `<node>
  <interface name="org.qingwu.Pointer">
    <method name="GetPointer">
      <arg type="i" name="x" direction="out"/>
      <arg type="i" name="y" direction="out"/>
    </method>
  </interface>
</node>`;

export default class QingwuPointerExtension extends Extension {
    enable() {
        this._bus = Gio.bus_get_sync(Gio.BusType.SESSION, null);
        const info = Gio.DBusNodeInfo.new_for_xml(IFACE_XML).interfaces[0];
        this._registration = this._bus.register_object(
            '/org/qingwu/Pointer', info,
            (connection, sender, path, interfaceName, methodName,
             parameters, invocation) => {
                if (methodName !== 'GetPointer') {
                    return;
                }
                const pointer = global.get_pointer();
                invocation.return_value(new GLib.Variant('(ii)', [
                    Math.round(pointer[0]), Math.round(pointer[1]),
                ]));
            },
            null, null);
        this._owner = Gio.bus_own_name_on_connection(
            this._bus, 'org.qingwu.Pointer',
            Gio.BusNameOwnerFlags.NONE, null, null);
    }

    disable() {
        if (this._owner) {
            Gio.bus_unown_name(this._owner);
            this._owner = 0;
        }
        if (this._bus && this._registration) {
            this._bus.unregister_object(this._registration);
        }
        this._registration = 0;
        this._bus = null;
    }
}
