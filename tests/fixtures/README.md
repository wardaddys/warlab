# tests/fixtures

Captured **real** output, verbatim, from this host on 2026-11-28 (Phase 1).
Read-only commands only; nothing was reconfigured to produce them. Parsers are
tested against these, not against hand-written approximations (PLAN §13.1).

| File | Command | Notes |
|---|---|---|
| `iw_dev.txt` | `iw dev` | Adapter A as `wlan1` (phy#10) **and** the internal card's phy#0, which carries an `Unnamed/non-netdev interface` (P2P-device) before `wlan0`. Adapter B was unplugged. |
| `iw_dev_info_wlan1_managed.txt` | `iw dev wlan1 info` | managed, not associated, so no `channel` line |
| `iw_phy_info_rtl8192eu.txt` | `iw phy phy10 info` | RTL8192EU / rtl8xxxu. Fractional MHz (`2412.0 MHz`), `(no IR)` in its own parens on ch 12 and 14 |
| `iw_reg_get.txt` | `iw reg get` | global `00` plus a self-managed `phy#0` block (`PK`) |
| `iw_link_not_connected.txt` | `iw dev wlan1 link` | `Not connected.` |
| `iw_link_connected.txt` | `iw dev wlan0 link` | the operator's own uplink, read only |

To refresh a fixture, re-run the same read-only command and update the
expected values in `tst_core.cpp`. Never put the adapter into another mode just
to capture output; a monitor-mode `iw dev info` fixture waits for Phase 2.
