# Brandalize

Brandalize is an ESP32-C5 passive Wi-Fi/BLE OUI brand census for the LilyGO T-Dongle-C5 LCD.

It is based on the radio/LCD foundation from `ouispy-c5`, but replaces detector-specific signatures with a rolling vendor leaderboard.

## Design

- Passively observe Wi-Fi AP/client MAC addresses and BLE public addresses.
- Ignore multicast and locally administered/randomized addresses for OUI attribution.
- Resolve the first 24 bits of each globally administered address against a generated IEEE MA-L/OUI table.
- Keep the most recent **1,000 unique devices** in a fixed-size ring.
- Maintain per-brand counts incrementally as devices enter and age out of the ring.
- Sort active brands by count and render as many rows as practical on the 160x80 LCD.

## OUI database

The firmware table is generated from the IEEE public OUI CSV rather than maintained by hand:

```sh
python3 tools/update_oui.py
```

The generator writes `main/oui_database.inc`. Commit the generated file so normal ESP-IDF builds do not require network access.

## Build

```sh
idf.py set-target esp32c5
idf.py build
idf.py flash monitor
```

## Status

Initial implementation is being brought over from `ouispy-c5`; radio/LCD support and generated OUI data are added in stages.

## License

MIT
