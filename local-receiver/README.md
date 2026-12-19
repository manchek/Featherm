# Local receiver for stock Featherm firmware

A small HTTP server that receives the uploads of Featherm sensor units (Adafruit
HUZZAH ESP8266 based temperature / humidity / probe monitors) on your own
network, instead of a remote cloud server. It needs no changes to the firmware:
the stock firmware lets you change where it sends its data from its built-in
configuration page.

Only the Python 3 standard library is used. There is nothing to install.

## What it does

- Accepts `PUT` (the method the firmware uses) and `POST` on any path, so the
  path part of the Server URL does not matter. The firmware default path is
  `/therm-api/upload`.
- Understands both kinds of upload:
  - **readings**: `{"id": ..., "uptime": ..., "reports": [{"time": ..., "probes": [...]}]}`
  - **stats**: `{"id": ..., "uptime": ..., "sysstats": {...}}`
- Handles `Content-Length` and chunked request bodies.
- Logs every request exactly as received to `raw-requests.log`, and one JSON
  line per upload to `reports.jsonl`, in the log directory.
- **Always answers `HTTP/1.1 200 OK`.** The firmware keeps unsent reports in a
  buffer and only clears it after a `200` response, so the reply must be 200.
  The firmware ignores the response body (it cannot be used to change settings).
- Optionally forwards each decoded upload as one JSON `POST` to a webhook URL.

The firmware talks plain HTTP only (no TLS), which is fine on a local network.

### Wire protocol

```
PUT /therm-api/upload HTTP/1.1
Host: <receiver-ip>:<port>
Content-Type: application/json
Content-Length: ...

{"id":"aabbccddeeff","uptime":301,"reports":[{"time":301,"probes":[{"id":"112233445566_tc","kind":"tc","value":21.5}]}]}
```

`id` is the device id (the unit's WiFi MAC address without colons). Probe ids
ending in `_tc` are temperatures and `_rh` humidity; `range` is the ultrasonic
distance sensor and `switch` the digital input.

## Quick start

```sh
cd local-receiver
python3 featherm_receiver.py
```

The server listens on `0.0.0.0:8099` and writes logs to `./logs`.
Check it from another machine:

```sh
curl http://<receiver-ip>:8099/health
# featherm-receiver ok
```

Send a test upload:

```sh
curl -i -X PUT http://<receiver-ip>:8099/therm-api/upload -H 'Content-Type: application/json' \
  --data '{"id":"aabbccddeeff","uptime":100,"reports":[{"time":100,"probes":[{"id":"range","value":0.63}]}]}'
```

### Options

Command-line flags override environment variables.

| Flag | Environment variable | Default | Meaning |
|---|---|---|---|
| `--host` | `FEATHERM_HOST` | `0.0.0.0` | address to listen on |
| `--port` | `FEATHERM_PORT` | `8099` | port to listen on |
| `--log-dir` | `FEATHERM_LOG_DIR` | `./logs` | directory for the log files |
| `--webhook-url` | `FEATHERM_WEBHOOK_URL` | *(empty: disabled)* | URL to POST each decoded upload to |

`python3 featherm_receiver.py --help` shows the same list.

To keep it running, use your favourite supervisor (systemd, cron `@reboot`,
etc.). Example systemd **user** unit:

```ini
[Unit]
Description=Featherm local receiver
After=network-online.target

[Service]
WorkingDirectory=%h/Featherm/local-receiver
ExecStart=/usr/bin/python3 %h/Featherm/local-receiver/featherm_receiver.py
Restart=on-failure

[Install]
WantedBy=default.target
```

## Pointing a stock Featherm at the receiver (no reflashing)

The stock firmware has **no over-the-air (OTA) update**, so reflashing means a
serial cable. It is not needed: the firmware has a built-in configuration web
page, served from its own WiFi hotspot, where the **Server URL** can be changed.

1. Start the receiver and note its IP address and port, e.g.
   `http://<receiver-ip>:8099/therm-api/upload`.
2. Put the unit into configuration mode: hold the button (GPIO0, shared with the
   red LED) for about 3–4 seconds, until the blue LED blinks once per second.
   Do **not** hold the button while powering the unit on; that enters firmware
   flashing mode.
3. On a phone or laptop, join the open WiFi network **`FeathermXXYYZZ`** (the
   last three bytes of the unit's MAC address, uppercase).
4. Open **`http://192.168.4.1/config`** in a browser. Write down the current
   settings, especially the current **Server URL**, so you can restore them.
5. Set **Server URL** to the receiver, for example:

   ```
   http://<receiver-ip>:8099/therm-api/upload
   ```

   - Plain HTTP only; `https://` is not supported.
   - The URL must contain a path (it must not be empty), e.g. `/therm-api/upload`.
   - A literal IP address avoids depending on DNS.
   - Use a port the receiver listens on; if you use port 80, the port can be omitted.
6. Press **Save**, then press **Exit** to return to the main page and **Restart** there (or
   power-cycle the unit).
7. Watch the receiver logs: `tail -f logs/reports.jsonl`. The first upload can
   take a few minutes after restart.

**Network reachability:** the receiver must be reachable from the WiFi network
the sensor is on. If the sensor is on a separate IoT network or VLAN, the router
or firewall must allow the sensor to reach the receiver's IP and port.

To go back, repeat the steps and restore the original Server URL.

## Optional: forward uploads to a webhook

Set `--webhook-url` (or `FEATHERM_WEBHOOK_URL`) to POST each decoded upload as
JSON to another service. For example, a Home Assistant webhook:

```sh
python3 featherm_receiver.py \
  --webhook-url http://homeassistant.local:8123/api/webhook/featherm
```

Home Assistant webhook triggers do not require an auth token; choose a webhook
id that is hard to guess, and keep the webhook local-only if possible. In Home
Assistant, create an automation with a *Webhook* trigger (`webhook_id: featherm`)
and read the fields from `trigger.json`, e.g. `trigger.json.values`.

The forward happens after the upload is logged. A slow or failing webhook never
changes the `200 OK` reply to the sensor; its result is recorded in the
`webhook` field of the JSONL entry.

## Log files

- `logs/raw-requests.log`: timestamp, client address, request line, headers and
  body of every request.
- `logs/reports.jsonl`: one JSON object per upload with the parsed JSON
  (`json`), the decoded form (`decoded`), and, if forwarding is enabled, the
  webhook result.

Both files are appended to and are not rotated; the log directory is ignored by
git.

### Example `reports.jsonl` entries

Readings upload (placeholder ids):

```json
{"received": "2026-01-01T12:00:00+00:00", "peer": "192.0.2.10:51234", "method": "PUT", "path": "/therm-api/upload", "type": "readings", "decoded": {"device": "aabbccddeeff", "type": "readings", "received": "2026-01-01T12:00:00+00:00", "uptime": 301, "values": {"temp_112233445566": 21.5, "humidity_112233445566": 55.2, "switch": 0, "range": 0.63}, "sample_times": {"temp_112233445566": 301, "humidity_112233445566": 301, "switch": 301, "range": 301}, "reports": [{"time": 301, "probes": [{"id": "112233445566_tc", "kind": "tc", "value": 21.5}, {"id": "112233445566_rh", "kind": "rh", "value": 55.2}, {"id": "switch", "kind": "sd", "value": {"value": 0, "off": 280, "on": 0, "change": 0, "duration": 300}}, {"id": "range", "value": 0.63}]}]}, "json": {"id": "aabbccddeeff", "uptime": 301, "reports": ["..."]}}
```

Stats upload:

```json
{"received": "2026-01-01T12:05:00+00:00", "peer": "192.0.2.10:51240", "method": "PUT", "path": "/therm-api/upload", "type": "stats", "decoded": {"device": "aabbccddeeff", "type": "stats", "received": "2026-01-01T12:05:00+00:00", "uptime": 600, "devname": "example", "stats": {"fw": "3.1.2", "net": {"fail_count": 0}}}, "json": {"id": "aabbccddeeff", "uptime": 600, "sysstats": {"...": "..."}}}
```

In `decoded.values`, probe names are derived generically: `<id>_tc` becomes
`temp_<id>`, `<id>_rh` becomes `humidity_<id>`, and other probes keep their id
(`range`, `switch`). The raw probe ids and values are preserved in
`decoded.reports` and in `json`. For switch probes, `values.switch` is the
switch state; the full on/off statistics stay in `reports`.
