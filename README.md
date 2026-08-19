# Brandalize

Brandalize is an ESP32-C5 passive Wi-Fi/BLE OUI brand census for the LilyGO T-Dongle-C5 LCD, derived from `ouispy-c5`.

## What it does

- Passively observes Wi-Fi AP/client MAC addresses across 2.4 GHz and 5 GHz.
- Passively observes BLE advertisements and uses only public BLE addresses for OUI attribution.
- Rejects multicast and locally administered/randomized addresses so randomized MACs do not pollute vendor counts.
- Resolves globally administered MACs against an IEEE MA-L/OUI vendor table.
- Maintains up to **1,000 currently active unique devices** across Wi-Fi and BLE together.
- Seeing an existing device refreshes its `last_seen` timestamp without increasing its brand count.
- A device that has not been observed for **8 seconds** expires from the live census and its brand count is decremented.
- If 1,000 simultaneously active devices are reached, the least-recently-seen device is evicted.
- Displays the eight most prevalent currently active brands and their counts on the 160x80 LCD.

The 8-second presence window is controlled by `BRAND_TRACKER_DEVICE_TIMEOUT_MS` in `main/brand_tracker.h` so it can be tuned after field testing. Because Brandalize sweeps both 2.4 GHz and 5 GHz, the timeout should remain comfortably longer than a complete radio sweep to avoid making quiet devices flicker in and out of the census.

The header shows `BRANDALIZE devices/brands`. The first three brands are highlighted.

## OUI database

`main/oui_database.inc` is generated from the IEEE public MA-L/OUI registry:

```sh
python3 tools/update_oui.py
```

Run this before release builds (and periodically thereafter) to refresh the complete registry, then commit the generated file. The checked-in small table is only a bootstrap sample so the source tree remains buildable before the first registry refresh.

## Build

ESP-IDF 5.x is expected.

```sh
python3 tools/update_oui.py
idf.py set-target esp32c5
idf.py build
idf.py flash monitor
```

## Privacy / behavior

Brandalize keeps only MAC addresses and their resolved brand references in volatile RAM. It does not associate to Wi-Fi networks, transmit probe traffic, or persist observed device history. OUI attribution identifies the registered address-block organization and should not be interpreted as a guaranteed device model or owner identity.

## License

MIT
