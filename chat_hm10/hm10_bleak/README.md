# hm10_bleak

Connects to an HM-10 straight from the PC's own Bluetooth adapter, using [bleak](https://github.com/hbldh/bleak). It exists for the direct BLE chat demo, [`chat_hm10-bleak.py`](../chat_hm10-bleak.py). To use the HM-10 from your own program, use [`hm10_esp32`](../hm10_esp32/README.md) instead.

```bash
uv add bleak   # in your own project; in this repository `uv sync` installs it
```

## Calls

bleak is asynchronous, so most calls need `await` inside an `async` function.

| Call | What it does |
|------|--------------|
| `HM10BleakClient(target_name=None, target_address=None)` | Chooses the HM-10 by name (`"HM10_Mega"`), by MAC address (`"88:C2:55:03:BC:D7"`), or both. |
| `await connect()` | Scans for up to 10 seconds, connects, and subscribes to notifications on characteristic `0xFFE1`. Returns `True` when connected, `False` if the device was not found. |
| `await write(data)` | Sends text in 20-byte chunks with a 20 ms pause between them. Returns the number of bytes sent, `0` if the link is down. |
| `await read(size=-1, timeout=0)` | Returns the text received so far, at most `size` characters. Returns `""` if there is none. |
| `await read_until(terminator='\n', timeout=-1)` | Waits for `terminator` and returns the text before it, without the terminator, like Arduino's `readStringUntil()`. Returns `""` on timeout. |
| `await disconnect()` | Closes the BLE connection. |

`timeout` is in seconds. `timeout=0` returns at once and `timeout=-1` waits with no limit, the same as in `hm10_esp32`.

`chat_hm10-bleak.py` shows them in use: one task prints each message `read_until()` returns while another reads the keyboard and calls `write()`.
