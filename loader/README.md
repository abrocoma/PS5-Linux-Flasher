# The two Linux loaders

Both are the official [ps5-linux-loader](https://github.com/ps5-linux/ps5-linux-loader) (commit `1893330`, the code of v2.6) with these changes (December 2026):

| Patch | In `usbloader.elf` | In `m2loader.elf` |
|---|---|---|
| `0001` closes the PS5's drives cleanly on the way into rest mode, so the PS5 doesn't repair its storage after Linux | yes | yes |
| `0002` only starts the M.2 (`/data/ps5-linux/`) and ignores USB drives | no | yes |

How `0001` works: Linux starts out of rest mode, so the PS5 system never gets to close its drives. The loader waits until the PS5's own programs have stopped for rest mode, then closes them. If they don't stop within two minutes, it leaves the drives alone, as before.

## Building

Needs the PS5 payload SDK (built with v0.41.1), `lld` and `xxd`.

```
git clone https://github.com/ps5-linux/ps5-linux-loader && cd ps5-linux-loader
git checkout 1893330
git am ../loader/0001-*.patch          # usbloader.elf
git am ../loader/0002-*.patch          # and this one for m2loader.elf
make PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
```

The result is `bin/ps5-linux-loader.elf`. License: GPL-3.0, like the official loader.
