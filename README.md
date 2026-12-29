# Linux Flasher for PS5

Flash Linux to a USB drive **from the PS5 itself**. No PC needed.

Linux Flasher is a payload for jailbroken PS5 consoles. It opens a page in the PS5 browser (or on your phone) where you download the image, pick a USB drive and press Flash.

It ships with one image: [PS5-CachyOS](https://github.com/abrocoma/PS5-CachyOS) 7.3.11 (2026-12-26).

![Linux Flasher](docs/images/linux-flasher-2.1.2.png)

<sub>Screenshot with example data.</sub>

## Features

- **One tap to download PS5-CachyOS** straight to the PS5, checked against its SHA-256. Works with jailbreak DNS setups; pause and resume.
- **Unpacks while writing**, so no extra space is needed.
- **Checks every byte:** after writing, the drive is read back and compared.
- **Safe by default:** your payload drive is never offered as a target, and drives that are too small are hidden.
- **Home screen tile** under Media, and it keeps running if you close the browser.
- **Start Linux from the M.2 without USB:** the **M2** button sets it up, GPU VRAM included. See [below](#start-linux-from-the-m2-without-usb).
- **Gets the Linux loaders:** one button puts the newest ones into Payload Manager. See [Loaders](#loaders).

## Download

- [Linux_Flasher.elf](https://github.com/abrocoma/PS5-Linux-Flasher/releases/latest/download/Linux_Flasher.elf): this app
- [usbloader.elf](https://github.com/abrocoma/PS5-Linux-Flasher/releases/latest/download/usbloader.elf): starts Linux from a USB drive
- [m2loader.elf](https://github.com/abrocoma/PS5-Linux-Flasher/releases/latest/download/m2loader.elf): starts Linux from the M.2 without USB

All versions are under [Releases](https://github.com/abrocoma/PS5-Linux-Flasher/releases).

## How to use

1. Copy `Linux_Flasher.elf` to the **root** of the USB drive you load payloads from.
2. Load it like any other payload. The page opens in the PS5 browser (or open the address from the notification on your phone).
3. **Image:** download **PS5-CachyOS 7.3.11** with the download icon (once), then select it.
4. **Destination:** select the USB drive to use. It will be **erased**. At least 16 GB, 64 GB or more recommended.
5. **Flash:** press **Flash image** and wait for **Done**. Then start Linux from the drive with [usbloader.elf](https://github.com/abrocoma/PS5-Linux-Flasher/releases/latest/download/usbloader.elf).

> [!WARNING]
> Your payload drive is only protected when `Linux_Flasher.elf` is in its root. If you load the payload another way, check the drive name and size before you press Flash.

- The download stays on the PS5 until you delete it (bin icon), so you can flash more drives without downloading again.
- To quit, use the power button at the top right.

## Start Linux from the M.2 without USB

![The M2 menu](docs/images/m2-menu-2.2.0.png)

For [PS5-CachyOS](https://github.com/abrocoma/PS5-CachyOS) on an M.2 SSD (experimental). The Flasher doesn't install Linux on the M.2 itself; that is done from CachyOS on a USB drive.

1. Install CachyOS on the M.2 with the [m2linux guide](https://github.com/abrocoma/PS5-CachyOS/tree/main/m2linux). **A full install erases the whole M.2, PS5 games included.**
2. In Linux Flasher, press **M2** (top right), then **Set up USB-less boot**. It downloads the starter (about 33 MB) to the PS5's internal storage and puts `m2loader.elf` into [Payload Manager](https://github.com/itsPLK/ps5-payload-manager), if you have it. You only do this once; **Get the newest loaders** in the same menu updates the loader later.
3. Optional: choose the GPU VRAM in the same menu and press **Set VRAM**. It applies the next time you start Linux from the M.2.
4. Start **m2loader** from Payload Manager, or load [m2loader.elf](https://github.com/abrocoma/PS5-Linux-Flasher/releases/latest/download/m2loader.elf) yourself. Do this at every start. It only starts the M.2; to start from a USB drive, use `usbloader.elf`. Gen3 M.2: insert it after the PS logo, before you load it.

Kernel updates on the M.2 work as usual; you don't have to set this up again.

## Loaders

| File | Starts Linux from |
|---|---|
| `usbloader.elf` | a USB drive |
| `m2loader.elf` | the M.2 only; USB drives are ignored |

- **No more "wasn't turned off properly" after Linux:** both close the PS5's drives cleanly before Linux starts, so the PS5 doesn't have to repair its storage. Tested on a PS5 Fat with 13.60; **not yet on a Slim, a Pro or other system software**. Back up your saves first and please [tell us](https://github.com/abrocoma/PS5-Linux-Flasher/issues) how it went.
- **Get them on the PS5:** press **M2**, then **Get the newest loaders**. They go into [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) (`/data/pldmgr/payloads/local/`), checked against their SHA-256. Without Payload Manager, load the files yourself.
- System software 3.00 to 13.60, like the [official loader](https://github.com/ps5-linux/ps5-linux-loader) they are built from. Source: [`loader/`](loader).

## Feedback

Please open an [issue](https://github.com/abrocoma/PS5-Linux-Flasher/issues) with your PS5 model (Fat disc / Fat digital / Slim / Pro), firmware, the USB drive and what happened. If something failed, attach `Linux_Flasher_report.txt` (saved next to the `.elf`) and a photo of the page.

## Building

The source is in [`src/`](src). Needs the [PS5 payload SDK](https://github.com/ps5-payload-dev/sdk) in `/opt/ps5-payload-sdk` (or set `SDK=`).

```
make -C src
```

## License

GPL-3.0-or-later. See [LICENSE](LICENSE) and [docs/THIRD_PARTY.txt](docs/THIRD_PARTY.txt).
