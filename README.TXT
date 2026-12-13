JOTINATOR FOR WINDOWS 1.00  -  Notes Wiki System
"Remembers everything. Forgets nothing."
Copyright (C) 2026 Jotinator Project.  MIT License (see the end of this file).
=====================================================================

Jotinator for Windows (JOTWIN.EXE) is a native 16-bit Windows 3.1 / 3.11
version of the DOS Jotinator notes wiki that ships with TENSOR-DOS
(C:\JOT\JOTINATR.EXE).  Both programs use the same notebook format, so one
notebook can be used from DOS and from Windows.

CONTENTS OF THE ZIP
  SETUP.EXE           the installer (run it from Windows)
  JOTWIN\JOTWIN.EXE   the program (icon included in the EXE)
  NOTES\              the sample notebook (the same one the DOS version uses)
  SRC\                full source + BUILD.SH (Open Watcom v2 on Linux)
  QEMU\               RUNQEMU.SH / INSTALL.SH and the automated test suite
  README.TXT          this file
  Keep SETUP.EXE, JOTWIN\, NOTES\ and README.TXT together: Setup installs
  from the folder it is started from.

INSTALL WITH SETUP (recommended)
  1. Put the unzipped files on the Windows machine (floppy, USB stick, network
     drive, or for a disk image: mcopy -s -i disk.img@@32256 jotinator-win ::/TEMP/).
  2. In Program Manager choose File > Run and type, for example,
        A:\SETUP.EXE                  (or C:\TEMP\JOTINATOR-WIN\SETUP.EXE)
     or from DOS:  WIN A:\SETUP.EXE
  3. Follow the screens: Welcome, your name and organization (shown in
     Jotinator's About box), the installation folder (default C:\APPS\JOTWIN;
     Change Folder... to pick another), then the type of installation:
        Typical    Jotinator and the Read Me file.
        Complete   also the sample notebook (to <drive>:\NOTES).
        Custom     tick the parts you want; Setup shows the space required and
                   the space free on the drive.
     Then the Program Manager group (default "Jotinator", or an existing group).
  4. Setup copies the files, adds the "Jotinator" and "Jotinator Read Me" icons
     and writes JOTINATR.INI.  "Run Jotinator" on the last screen starts it.
  Notes:
  - Setup never overwrites a notebook: if <drive>:\NOTES\HOME.TXT already
    exists the sample notebook is not copied.
  - Exit Setup (or Esc, or Cancel while copying) asks first; if you leave while
    files are being copied, the files and folders this run created are removed.
  - SETUP.EXE /L writes a log to WINDOWS\JOTSETUP.LOG.  /PACE:n waits n ms after
    each file (only useful for demonstrations and screenshots).
  - The setup look follows the style of early-90s Windows installers; all of
    its artwork and wording are original to this project.

INSTALL BY HAND (alternative)
  1. unzip jotinator-win.zip -d jotinator-win
  2. Copy JOTWIN to C:\APPS\JOTWIN on the Windows machine, and (optional)
     NOTES to C:\NOTES.  For a disk image (TENSOR-DOS images, partition at
     sector 63) with mtools:
        sh jotinator-win/QEMU/INSTALL.SH tensordos-250mb.img
     or by hand:
        export MTOOLS_SKIP_CHECK=1
        mmd   -i disk.img@@32256 ::/APPS ::/APPS/JOTWIN
        mcopy -i disk.img@@32256 jotinator-win/JOTWIN/JOTWIN.EXE ::/APPS/JOTWIN/
        mcopy -s -i disk.img@@32256 jotinator-win/NOTES ::/
     On a real machine copy the files from a floppy or USB stick:
        MD C:\APPS\JOTWIN
        COPY A:\JOTWIN\*.* C:\APPS\JOTWIN
        XCOPY A:\NOTES C:\NOTES /S /E
  3. Add the icon: in Program Manager pick a group, then
     File > New > Program Item > OK, and enter
        Description:        Jotinator
        Command Line:       C:\APPS\JOTWIN\JOTWIN.EXE
        Working Directory:  C:\APPS\JOTWIN
     The red-target notebook icon comes from the EXE.
  4. Run it: double-click the icon, or from DOS:
        WIN C:\APPS\JOTWIN\JOTWIN.EXE
  To try it in QEMU on Linux (works on a copy of the image):
        sh jotinator-win/QEMU/RUNQEMU.SH tensordos-250mb.img            (1024x768x24)
        sh jotinator-win/QEMU/RUNQEMU.SH tensordos-250mb.img vga        (640x480, 16 colours)
        sh jotinator-win/QEMU/RUNQEMU.SH tensordos-250mb.img 1920x1080x24

COMMAND LINE
  JOTWIN.EXE [notebook-directory] [/N] [/L]
    notebook-directory  open (or create) this notebook
    /N                  no splash window
    /L                  write a test log JOTWIN.LOG next to JOTWIN.EXE
  Without a directory it opens the most recent notebook, else \NOTES on the
  current drive or C:\NOTES, else it offers New / Open Notebook.

THE WINDOW
  Left: the Index, a tree of all pages (+/- expands, folders have subpages).
  Right: the page.  View mode shows the page formatted: the = Title = heading
  in bold, [[links]] blue and underlined (magenta = the page does not exist
  yet; following it creates it), **bold**, __highlight__, * bullets and
  [ ] / [*] / [x] checkboxes.  Edit mode (F2) is a plain text editor.
  Toolbar: Back, Forward, New Page, Save, Search, Today's Journal.
  Status bar: View/Edit mode, Page N of M, Saved/Modified, F1 Help.
  You are always asked before unsaved changes are thrown away.

KEYS
  F2               view / edit mode          Ctrl+S   save
  Ctrl+N           new page                  Ctrl+P   new subpage
  Ctrl+R           rename page (optionally fixes links in other pages)
  Ctrl+F           search the notebook       Ctrl+G   find in page, F3 next
  Ctrl+B           backlinks                 Alt+D    today's journal page
  Alt+Left/Right   back / forward            Alt+Up   parent page
  Alt+Home         home page                 F6, Tab  switch Index / page
  Ctrl+Enter       follow the link (also Enter in view mode, double-click
                   or Ctrl+click with the mouse)
  Up/Down          move the cursor line      Left/Right  previous/next link
  Space            toggle the checkbox on the cursor line (Ctrl+T in edit)
  Ctrl+L / Ctrl+D  insert link / date (edit mode)
  Alt+N, Ctrl+O    new / open notebook       Alt+1..4  recent notebooks
  F5               rescan the notebook       F1       all keys
  Alt+X            exit
  Page menu: Move... and Delete...

NOTEBOOK FORMAT (identical to the DOS version)
  A notebook is a directory.  Every page is a text file NAME.TXT whose first
  line is  = Title = ;  subpages of NAME.TXT live in the directory NAME\.
  Titles become 8.3 file names (e.g. "Win Page" -> WIN_PAGE.TXT); on a
  clash ~1, ~2 ... are used.  Links: [[Page]], [[Parent:Child]],
  [[:Absolute:Page]], [[+Subpage]], [[Page|label]].  Journal pages are
  Journal:YYYY:MM:DD (files JOURNAL\2026\11\02.TXT).  Files are CP437 text
  with CR LF; the Windows version converts to/from the Windows character set
  and shows pages that cannot be converted losslessly in the OEM font.

RECENT NOTEBOOKS
  The last 4 notebooks are kept in JOTINATR.INI in the Windows directory
  (normally C:\WINDOWS\JOTINATR.INI), section [Recent], keys 1..4, written
  with the Windows private-profile API.  The DOS version keeps its own
  JOTINATR.INI next to JOTINATR.EXE, so the two lists are separate.

LIMITS                      DOS 1.0        Windows 1.00
  pages per notebook        320            1000
  page size                 64 KB          64 KB to view; edit up to the
                                           64 KB EDIT control limit (CR LF
                                           counted); larger: view only
  nesting depth             7              7
  path length               66             66
  title length              40             40
  search results shown      100            200
  recent notebooks          4              4

REQUIREMENTS
  Windows 3.1 or Windows for Workgroups 3.11, 386 Enhanced mode, any
  display driver from 640x480 16 colours to 1920x1080 true colour.  It is a
  286 protected-mode program with no 386 code, so Windows 3.1 Standard mode
  should work too (not tested: Windows for Workgroups 3.11 has no Standard
  mode).  About 250 KB of memory.

BUILDING FROM SOURCE (Linux)
  Install Open Watcom v2 (https://github.com/open-watcom/open-watcom-v2,
  "Current-build" snapshot ow-snapshot.tar.xz) and run
     WATCOM=/path/to/watcom sh SRC/BUILD.SH
  It compiles JOTWIN.C and NOTEBOOK.C (large model, 286), compiles
  JOTWIN.RC with wrc, links with wlink (system windows) and binds the
  resources marking the EXE as a Windows 3.1 application.  MKART.PY
  (Python + Pillow) redraws the toolbar bitmaps and the icon; prebuilt
  copies are included.  The same script then builds SETUP.EXE from SETUP.C,
  SETUP.RC and SETUP.LNK (with DDEML.LIB); SETUPART.PY draws its setup-type
  pictures and floppy icon.

LICENSES
  Jotinator for Windows is original code, MIT License (below).  The notebook
  engine reuses logic from the project's own DOS JOTINATR.C.  No GPL or
  Microsoft code is used.  SETUP.EXE is also original (MIT): it imitates the
  general look of early-90s installers only; it contains no Microsoft logos,
  names, bitmaps or other resources, and its art (SETUPART.PY) and text were
  made for this project.  SETUP.EXE uses DDEML.DLL, which is part of Windows
  3.1, to talk to Program Manager.  JOTWIN.EXE and SETUP.EXE link only the Open Watcom C runtime
  library, which is distributed under the Sybase Open Watcom Public License
  1.0; that license places no conditions on programs built with Open Watcom
  (only on changes to Open Watcom itself).

TESTED (QEMU 386 Enhanced mode, Windows for Workgroups 3.11, TENSOR-DOS)
  640x480x16 (VGA), 640x480x256, 800x600x64K, 1024x768x16M, 1280x1024x16M,
  1920x1080x64K and 1920x1080x16M (VBESVGA).  SETUP.EXE: 640x480x16,
  800x600x64K and 1024x768 (Typical, Complete, Custom, Cancel/Resume, Exit).
  Not tested: real hardware, Standard mode, plain Windows 3.1, installing
  from a real floppy.

MIT LICENSE
  Copyright (c) 2026 Jotinator Project

  Permission is hereby granted, free of charge, to any person obtaining a
  copy of this software and associated documentation files (the
  "Software"), to deal in the Software without restriction, including
  without limitation the rights to use, copy, modify, merge, publish,
  distribute, sublicense, and/or sell copies of the Software, and to permit
  persons to whom the Software is furnished to do so, subject to the
  following conditions:

  The above copyright notice and this permission notice shall be included
  in all copies or substantial portions of the Software.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL
  THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
  FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
  DEALINGS IN THE SOFTWARE.
