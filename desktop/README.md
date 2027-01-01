# The laptop's desktop

Everything that makes the desktop look and behave the way it does: panel, keys, window theme, menus, notifications, small scripts.
The laptop is the source. `desktop/sync pull` copies it here, `desktop/sync restore` shows what it would put on a computer and
`--do` puts it there, keeping the old files.

`LIST` names every file that may be copied; nothing else ever is. The copy stops at addresses, keys and passwords, and leaves out
lists of what was opened lately. **Never add** anything about networks, places, backups, accounts or other people's computers:
this repository is public.

Not in here, to be fetched once: the Sugar cursor theme, Noto Sans, rofi, blueman, the Xfce panel's Whisker menu. The panel pieces
(`frost-pills`, `frost-bits`), the toast and the stills come from `../look`.
