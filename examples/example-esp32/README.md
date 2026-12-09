# example-esp32

ESP32-S3 sample. A browser page is the author surface. The desktop engine is not linked, and this folder does not call `add_rigkit_application`.

The scene is a Rig document: status colour is [`rig.paint.solid`](../../docs/contract/RigWorks/schemas/paint/solid.md), ESP-NOW is [`rig.io.espnow`](../../docs/contract/RigWorks/schemas/io/espnow.md) with the action `espnow.send`. [`device.rig`](device.rig) is that scene. Wi-Fi is not an entity here. It is the preference section `host.radio`, same fields as [`rig.io.wifi`](../../docs/contract/RigWorks/schemas/io/wifi.md), stored in NVS. The STA password is a separate write-only key. GET never returns it.

The page lists preference sections and `rig.ui.panel` / `rig.ui.control` / `rig.ui.action` rows from the scene document. It does not hard-code an ESP-NOW form. rigEspnow owns the panel data. `rig.ui.group` is not rendered yet. There is no `IMui` / rigImGui on the board — the browser fulfills the same POD by reading `device.rig` over HTTP, with live cache on WebSocket `/ws` when available.

## Run on a PC

The self-test is the same Setup / Update / Draw with a stub radio. ESP-NOW is not in that build, so a send reports that. No network and no board.

```bash
cmake -S examples/example-esp32 -B examples/example-esp32/build
cmake --build examples/example-esp32/build
ctest --test-dir examples/example-esp32/build --output-on-failure
```

The executables are under `examples/example-esp32/build/bin/` (a multi-config generator adds a configuration directory). When optional packs `rigDmx`, `rigSacn`, and `rigNet` are checked out locally, the same CMake tree also builds and tests `example-esp32-dmx` (compiled with `-DRIGKIT_MCU` and C++17, without `rigkit`) to verify DMX buffer bounds, E1.31 codec round-trip, and UDP loopback TX/RX cadence.

## Flash

Default env `esp32s3`: Wi-Fi page and ESP-NOW, status pixels on GPIO 47 (two WS2812, GRB). Sets `-DRIGKIT_ESP_WIFI_DEFAULT_MODE=1` so the sign-off image boots into SoftAP **RigKit** (`http://192.168.4.1`, mDNS `<hostname>.local`). The library default is `0` (`off`, matching `rig.io.wifi`). `esp32s3-psram` shows the headless OPI-PSRAM template (boots with radio off, body buffer in PSRAM; send `radio ap` on USB serial to enable). The page prefers WebSocket `/ws` for live cache (HTTP poll is the fallback). Telnet on port **2323** and USB serial both accept `radio off | ap | sta | ap-sta | status` and `help` (not GRBL). If `sta` fails to join within 20 s it falls back to SoftAP and retries STA every 60 s when idle.

```bash
pio run -t upload -e esp32s3
pio device monitor -e esp32s3
```

From `examples/example-esp32`. 16MB flash, USB CDC, same class of board as the Pebble / Roboy ESP32-S3.

`esp32s3-audio` adds `RIGKIT_ESP_AIRPLAY` and `RIGKIT_ESP_I2S` (BCLK 40, WS 38, DOUT 39). AirPlay does not advertise a speaker. The page says the receiver is not linked until a receiver library is wired in. `esp32-a2dp` is the original ESP32: Classic A2DP plus I2S. That flag does not build on ESP32-S3.

Flags live in [`firmware/esp/include/rig_esp_features.h`](../../firmware/esp/include/rig_esp_features.h). Absent means that path is not in the binary.

## Sign-off

1. Flash `esp32s3` and join RigKit.
2. Open the page. Change the colour. GPIO 47 follows `rgba`. Alpha scales the pixels. There is no radio tint. Status updates arrive over `/ws` when connected.
3. Set the radio to `sta`, then `off`. The page goes away with the radio.
4. On the serial port or Telnet `192.168.4.1:2323`, send `radio ap`. The access point comes back.
5. Send ESP-NOW. Serial prints `lastResult`. A second board is optional.

Link, RSSI, the password, and the send result stay out of the document. Pending is a mailbox, not a field.

This sample does not change `src/` and does not rebuild the Pi host. The firmware is untested until a board is flashed. The self-test is the check on a PC.
