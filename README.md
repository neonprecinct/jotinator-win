# Jotinator for Windows 3.11

*"Remembers everything. Forgets nothing."*

Jotinator for Windows (`JOTWIN.EXE`) is a native 16-bit Windows 3.1 / 3.11 notes wiki. It's the Windows version of the DOS Jotinator that ships with TENSOR-DOS, and both use the same notebook format, so one notebook works from DOS and from Windows.

![Main window](screenshots/main-ui.png)

## Download

Grab `jotinator-win.zip` from the [Releases](../../releases) page. It contains `SETUP.EXE` (a classic-style installer), the program, a sample notebook, and the full source. Run `SETUP.EXE` from Program Manager's File > Run.

## Repository layout

- `src/` – C source, resources, and `BUILD.SH` (builds with Open Watcom v2 on Linux)
- `notes/` – the sample notebook
- `qemu/` – QEMU run/install scripts and the automated test suite
- `screenshots/` – screenshots from testing
- `README.TXT` – the full manual from the release zip

## Tested

QEMU, 386 Enhanced mode, Windows for Workgroups 3.11 on TENSOR-DOS, from 640x480x16 up to 1920x1080x16M (VBESVGA). Not yet tested on real hardware, in Standard mode, on plain Windows 3.1, or installing from a real floppy.

## License

MIT. See [LICENSE](LICENSE). No Microsoft code or files are included.
