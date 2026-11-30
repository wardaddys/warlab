# warlab

warlab is a native Qt 6 desktop console for two USB Wi-Fi adapters. It puts
everything the hardware can do behind one window: identify the sticks, flip
them between managed, monitor and AP, scan the 2.4 GHz band, capture handshakes,
inject frames, stand up a test AP, and read back an audit trail of every
privileged thing it ran. Nothing it does leaves the machine it runs on.

It was built for a pair of Realtek RTL8192EU adapters on KDE Plasma 6 under
Wayland, and that is where it is tested. There is no web view, no Electron, no
embedded browser, and no network service of any kind. It is a plain Qt Widgets
application that talks to the kernel through `iw`, `nl80211` tooling, and a
single small helper that runs as root.

## What it does

The window is split into a home view and seven tabs. Home shows both adapters at
a glance with their mode, channel and transmit power. The rest line up roughly
the way you work: pick the adapters, set the radio, scan, capture, inject, run
an AP, and audit.

Passive work is the default and transmits nothing: scanning, listening for
handshakes, watching stations come and go. Anything that actually puts energy on
the air, like injection or running an AP, sits behind an explicit arm step that
you have to flip on first, and every armed action is written to the log.

The adapters are 2.4 GHz only, so there is nothing here for 5 GHz. Identity is
tracked by each adapter's permanent MAC rather than by interface name, because
`wlanX` numbers shuffle on replug and NetworkManager randomises the running MAC.
Swap the two sticks between ports and warlab still knows which is A and which is
B.

## Building

You need Qt 6.5 or newer (6.11 is what it is developed against), CMake 3.21+,
Ninja, and a C++20 compiler.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build
./build/warlab
```

Opening `CMakeLists.txt` in Qt Creator and hitting Run works too. The unit
tests build by default and cover the pure logic: BSSID scope rules, the `iw`
output parsers against captured fixtures, adapter lettering, and audit records.

```bash
ctest --test-dir build --output-on-failure
```

## Installing

Run the install step once the build is green:

```bash
sudo cmake --install build
```

That lays down the `warlab` binary, the privileged `warlab-helper` under
`libexec`, a polkit policy, a NetworkManager drop-in that keeps the two lab
adapters unmanaged, and a udev rule for stable naming. After installing, reload
udev and NetworkManager so the drop-ins take effect:

```bash
sudo udevadm control --reload-rules && sudo udevadm trigger
sudo nmcli general reload
```

The polkit policy points at `/usr/libexec/warlab-helper`. If you install the
helper somewhere else, point warlab at it with the `WARLAB_HELPER` environment
variable so the policy and the binary agree.

## The privilege split

The GUI runs as you, never as root. The only part that needs privilege is a
small helper that takes a fixed set of actions as plain argv, validates every
parameter against a scope file before it touches anything, and appends what it
ran to `/var/log/warlab/audit.jsonl`. It is launched through `pkexec`, so the
authentication prompt is the system's own.

The helper also has a broker mode. The first privileged action authenticates
once and then the broker stays alive and reads further requests over a pipe, so
a run of radio changes does not prompt you for each one. Stopping an action
aborts the work without tearing down the window or your session.

## Use it on your own gear

This is a lab tool for hardware you own. It expects two RTL8192EU adapters and
drives them only on your own networks, in a controlled space. Copy
`config/adapters.example.json` to `config/adapters.json` and let the app fill in
your real adapter MACs on first run; that file stays local and is never
committed. The NetworkManager and udev files under `packaging/` are templates
with placeholder MACs and USB port paths, so edit them to match your own sticks
before you install.

Active transmission is something you turn on deliberately, for your own
equipment, with full knowledge of your local rules on what may go on the air.
Everything it captures stays on the machine.

## License

Released into the public domain under the Unlicense. See `LICENSE`.
