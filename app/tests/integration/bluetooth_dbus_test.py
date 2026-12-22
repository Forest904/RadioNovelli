"""Private real D-Bus daemon + fake BlueZ/BlueALSA. No system bus or hardware."""
import subprocess
import sys
import tempfile
import socket
import threading
from pathlib import Path
import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

DBusGMainLoop(set_as_default=True)
SINK = '0000110b-0000-1000-8000-00805f9b34fb'
DEV = '/org/bluez/hci0/dev_01_02_03_04_05_06'
FOREIGN = '/org/bluez/hci0/dev_01_02_03_04_05_07'
errors = []

class Model:
    paired = False
    connected = False
    resolved = False
    pcm = False
    removed = False
    discovering = False
    agent = None
    owner = None
    agent_checks = 0
    bad_profile = False
    delay_pair = False

m = Model()

class Objects(dbus.service.Object):
    @dbus.service.method('org.freedesktop.DBus.ObjectManager', out_signature='a{oa{sa{sv}}}')
    def GetManagedObjects(self):
        result = {
            '/org/bluez/hci0': {'org.bluez.Adapter1': {'Powered': dbus.Boolean(True), 'Discovering': dbus.Boolean(m.discovering)}},
            FOREIGN: {'org.bluez.Device1': {'Address': '01:02:03:04:05:07', 'Alias': 'Foreign headset', 'Paired': dbus.Boolean(True), 'Connected': dbus.Boolean(True)}}
        }
        if not m.removed:
            # Missing name and UUIDs before SDP are intentional.
            props = {'Alias': '01-02-03-04-05-06', 'Address': '01:02:03:04:05:06', 'Paired': dbus.Boolean(m.paired),
                     'Connected': dbus.Boolean(m.connected), 'ServicesResolved': dbus.Boolean(m.resolved)}
            if m.discovering:
                props['Name'] = 'Cuffie studio'
                props['Alias'] = '01-02-03-04-05-06'
            if m.resolved:
                props['Alias'] = 'Alias personale'
                props['Name'] = 'Cuffie studio'
                props['UUIDs'] = dbus.Array([SINK], signature='s')
            # Keep chosen device first for the probe's deliberate assertions.
            result = {DEV: {'org.bluez.Device1': props}, **result}
        return result

class Manager(dbus.service.Object):
    @dbus.service.method('org.bluez.AgentManager1', in_signature='os', sender_keyword='sender')
    def RegisterAgent(self, path, capability, sender=None):
        assert capability == 'NoInputNoOutput'
        m.agent, m.owner = path, sender

class Adapter(dbus.service.Object):
    @dbus.service.method('org.bluez.Adapter1')
    def StartDiscovery(self):
        m.discovering = True
        if m.removed: m.bad_profile = True

    @dbus.service.method('org.bluez.Adapter1')
    def StopDiscovery(self): m.discovering = m.bad_profile = False

    @dbus.service.method('org.bluez.Adapter1', in_signature='o')
    def RemoveDevice(self, path):
        assert path == DEV
        m.removed = True

class Device(dbus.service.Object):
    @dbus.service.method('org.freedesktop.DBus.Properties', in_signature='ssv')
    def Set(self, interface, prop, value):
        assert interface == 'org.bluez.Device1' and prop == 'Trusted' and bool(value)
        assert m.paired
        m.trusted = True

    @dbus.service.method('org.bluez.Device1')
    def DelayNextPair(self): m.delay_pair = True

    @dbus.service.method('org.bluez.Device1')
    def CancelPairing(self): m.delay_pair = False

    @dbus.service.method('org.bluez.Device1', async_callbacks=('reply', 'error'))
    def Hang(self, reply, error): pass

    @dbus.service.method('org.bluez.Device1', async_callbacks=('reply', 'error'))
    def Pair(self, reply, error):
        if m.delay_pair: return
        agent = dbus.Interface(self.connection.get_object(m.owner, m.agent, introspect=False), 'org.bluez.Agent1')
        def failed(exc):
            errors.append(str(exc)); error(exc)
        def accepted():
            m.agent_checks += 1
            def rejected(exc):
                if exc.get_dbus_name() != 'org.bluez.Error.Rejected': return failed(exc)
                m.agent_checks += 1
                def numeric_rejected(exc):
                    if exc.get_dbus_name() != 'org.bluez.Error.Rejected': return failed(exc)
                    m.agent_checks += 1
                    m.paired = m.connected = m.resolved = True
                    reply()
                agent.RequestConfirmation(dbus.ObjectPath(DEV), dbus.UInt32(123456),
                    reply_handler=lambda: failed(dbus.DBusException('numeric comparison silently accepted')),
                    error_handler=numeric_rejected)
            agent.RequestAuthorization(dbus.ObjectPath(FOREIGN),
                reply_handler=lambda: failed(dbus.DBusException('foreign device accepted')), error_handler=rejected)
        agent.RequestAuthorization(dbus.ObjectPath(DEV), reply_handler=accepted, error_handler=failed)

    @dbus.service.method('org.bluez.Device1', in_signature='s')
    def ConnectProfile(self, uuid):
        assert uuid == SINK and m.resolved
        m.connected = m.pcm = True

    @dbus.service.method('org.bluez.Device1')
    def Disconnect(self): m.connected = m.pcm = False

class Audio(dbus.service.Object):
    @dbus.service.method('org.freedesktop.DBus.Properties', in_signature='ss', out_signature='v')
    def Get(self, interface, prop):
        assert interface == 'org.bluealsa.Manager1' and prop == 'Profiles'
        return dbus.Array(['A2DP-source', 'A2DP-sink'] if m.bad_profile else ['A2DP-source'], signature='s')

    @dbus.service.method('org.freedesktop.DBus.ObjectManager', out_signature='a{oa{sa{sv}}}')
    def GetManagedObjects(self):
        if not m.pcm: return {}
        return {'/org/bluealsa/hci0/dev_01_02_03_04_05_06/a2dpsrc/sink': {'org.bluealsa.PCM1': {
            'Device': dbus.ObjectPath(DEV), 'Transport': 'A2DP-source', 'Mode': 'sink'}}}

with tempfile.TemporaryDirectory(prefix='radio4g-bt-test-') as tmp:
    daemon = subprocess.Popen(['dbus-daemon', '--session', '--nofork', '--print-address=1',
                               f'--address=unix:path={tmp}/bus'], stdout=subprocess.PIPE, text=True)
    try:
        address = daemon.stdout.readline().strip()
        subprocess.run([sys.argv[1], address, 'unavailable'], check=True, timeout=3)
        listener = socket.socket(socket.AF_UNIX)
        listener.bind(tmp + '/silent'); listener.listen(1)
        hold = threading.Event()
        def silent_bus():
            peer, _ = listener.accept()
            with peer: hold.wait(4)
        thread = threading.Thread(target=silent_bus); thread.start()
        try:
            subprocess.run([sys.argv[1], 'unix:path=' + tmp + '/silent', 'unavailable'], check=True, timeout=3)
        finally:
            hold.set(); thread.join(timeout=5); listener.close()
        bus = dbus.bus.BusConnection(address)
        names = [dbus.service.BusName(n, bus=bus) for n in ('org.bluez', 'org.bluealsa')]
        objects = [Objects(bus, '/'), Manager(bus, '/org/bluez'), Adapter(bus, '/org/bluez/hci0'),
                   Device(bus, DEV), Audio(bus, '/org/bluealsa')]
        probe = subprocess.Popen([sys.argv[1], address])
        loop = GLib.MainLoop()
        def poll():
            if probe.poll() is None: return True
            loop.quit(); return False
        GLib.timeout_add(20, poll)
        GLib.timeout_add_seconds(12, lambda: (probe.kill(), loop.quit(), False)[-1])
        loop.run()
        assert probe.wait(timeout=2) == 0 and not errors, errors
        assert m.agent_checks == 3 and m.trusted and m.removed and not m.discovering and not m.delay_pair
        bus.close()
    finally:
        daemon.terminate(); daemon.wait(timeout=3)
