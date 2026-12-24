# Leo on the reader

This is CrossPoint Reader 2.0.0 with one addition: Leo's to-do list. The reader
starts on the list, shows it on the sleep screen, and keeps a full copy on its
own SD card, so it works with no connection at all.

The list itself belongs to Leo, the agent running on a computer (`~/Leo/leo-agent/agent`). The
reader is Leo's display: a sync sends up what was checked off or
changed here and brings down Leo's current list and note.

CrossPoint itself is unchanged and one tile away: **Books**, in the Apps tab. CrossPoint's home menu has a **Leo** entry to come back, and
the reader returns to Leo whenever it wakes with no book open.

## Using it

Five tabs, shown in a strip under the masthead:

| Tab | What it shows |
| --- | --- |
| Today | Leo's note, the first move as a black card, a way into the routine part that fits the hour, and what else is due now |
| To-do | everything, in Today / Later / Done, and "Add a task" |
| Routine | today's routine by part of the day (Morning, Night, ...), set per day of the week |
| Gym | the next session in the training rotation |
| Apps | one grid of icons: Sync, Books, Notes, Calendar, each sheet written in the Leo app, Settings (Pair with phone, Appearance, While asleep, versions) |

The tabs are named as the Leo app names them (since leo.19). Routine and Gym
show only when the phone has sent one: the app sends nothing for a part the
person turned off, and the tab goes away at the next sync.

| Button | Does |
| --- | --- |
| Side Up / Down | move through the rows of a tab |
| Front Left / Right | change tab |
| Confirm | check a task or exercise off (or reopen it); open a row or a tile |
| Hold Confirm | on a task: Put in Today, Due date, Edit, Delete. On an exercise: change the load |
| Back | close an open page, then return to the Today tab |

The selected row has a heavy bar at its left edge and shows its full text.

The list is ordered for you:

- **First move**: the single top item. Leo can choose it; otherwise it is the
  most pressing by date.
- **Today**: anything due today or tomorrow, anything past its date, and
  anything put there by hand. On the same day a real deadline comes before
  something only put there by hand. Seven at most; the rest wait in Later.
- **Later**: dated tasks by date, then undated ones.
- **Done**: what you checked off, struck through.

Dates show as `today`, `tomorrow`, `Wed 2d`, `11-23 7d`. A date that has passed
shows as the plain date. There are no counts of what is late or undone.

## Notes

Notes, in Apps (since leo.22; a tab in leo.21), shows the notes from the phone,
to read only. Confirm opens one, the side buttons turn its pages. In order:
jotted thoughts first, then the most recently changed. They are kept as
`/leo/notes/01.txt` and on, one marked line for each heading, paragraph, bullet
or checkbox (`lib/Leo/LeoNotes.h`). They cross only when they changed: the
upload says which set is here (`#notes <key>`) and how long a reply there is
memory for (`#room <bytes>`). The phone sends the whole set, shortened to fit,
or, with no room for any, leaves the ones here alone. At most fourteen notes,
6 KB each and 24 KB together; a longer one ends by saying that the rest is in
the app. Needs Leo 1.7.0 on the phone.

There is no lock on the reader: whoever holds it can read the notes, and they
are plain text on the card. The web file manager does not serve or change them
(`src/network/ProtectedPaths.h`).

## Calendar

Calendar, in Apps (since leo.23), shows the next two weeks from the phone's
calendars, to read only: a heading for each day, then its events by time. It is
as the phone had it at the last sync, and days gone by are left out. It crosses
the way the notes do, only when it changed (`#cal <key>` in the upload), and is
kept whole in `/leo/calendar.txt` (`lib/Leo/LeoCalendar.h`). Like the notes, it
can be read by whoever holds the reader. A switch in the app (Menu, Connections)
stops sending it. Needs Leo 1.7.0 on the phone, allowed to read calendars.

## Asleep

The sleep screen shows the list, as paper would. For someone who would rather
it didn't, Apps, Settings, While asleep changes it to a page that says only
that the reader is closed.

## Apps

The Apps tab is a grid of tiles, three to a row. The side buttons move through
them, Confirm opens one, and the selected tile's name and one line about it
show at the foot. Sync and Books act at once; Settings and each app open as a
page inside the tab, and Back closes the page.

An app is a sheet of rows the person writes in the Leo app, on its Work tab
(Leo 1.7.0, with Work turned on): the reader only shows it. It is one file, `/leo/apps/<id>.txt` (the id in lowercase
letters, digits and `-`):

    # Scope dial-in
    > .308, 168 gr, zeroed at 100 yd
    @ target
    ## Elevation
    300 yd = 4.8 MOA up
      19 clicks

`# ` is the title, `> ` one line about it, `@ ` its icon (`target`, `plan`,
`list`, `calc`, `books`; with none, the tile shows the title's first letter),
`## ` opens a section. Any other line is a row, ` = ` splitting it into text
and a value at the right; an indented line is the detail of the row above.
At most 12 apps, 80 rows and 8 KB each; the phone sends 24 KB together at most,
and less when the reader says it has less room.

The phone sends its apps after the list in a sync reply (`apps N`, then
`app <id> <lines>` and the file's lines for each, then `endapps`), and the
card's apps become exactly those. A reply with no apps block, or one cut
short, leaves the card's apps alone. So a file copied on by hand stays until a
phone with Work on and a first sheet made syncs, and turning Work off leaves
the last sheets here.

## Routine

The routine comes from `mind/routine.md` on Leo's machine and is set by day of
the week: the reader is sent the whole week and shows today's items. The first
row switches between parts (Confirm moves to the next); Confirm on an item
ticks it. Ticks clear at the start of a new day and are sent to Leo at the next
sync, along with any from days in between. Until the clock is set, every item
is shown.

## Training

The Gym tab shows the next session of the rotation Leo keeps
(`mind/body/program.txt` on Leo's machine): each exercise with its sets and
reps and the load last used, and a bar of segments that fills as you go.

- Confirm marks an exercise done. Hold Confirm to step its load by 5 or 10.
- "Finish session" records it and moves to the next session. One exercise is
  enough; a short session counts.
- A missed day skips nothing: the next session is always the next in line.
- A session left part-done stays open, across days, until "Finish session".
  It is recorded for the day it was started. (`leo train undo` on Leo's
  machine takes back the last recorded session.)
- Everything is kept on the card and sent to Leo at the next sync, which also
  brings back the program with the loads updated.

The tab appears after the first sync that brings a program.

## Syncing with Leo

Put one line in `/leo/config.txt` on the SD card (`leo setup reader` on Leo's
machine prints it):

    token=...

(Since leo.18 no screen offers this: the reader syncs only with the Leo app,
over Bluetooth, from the **Sync** tile in Apps. The Wi-Fi code below is
kept in the tree, unused.)

The System tab then offered **Sync with Leo**. It joins your saved WiFi, finds
Leo's machine on that network by itself, trades the list, routine and training
with it, sets the clock from Leo's, and restarts. No address is configured, so
it keeps working when the network changes or Leo moves to another machine. (A
`server=http://address:8377` line can name the machine outright, for a network
that blocks the search.)

- The reader's list is replaced only by a reply that arrived whole. Any
  failure (no WiFi, Leo's machine off, a reply cut short) shows "Not synced"
  and leaves the list exactly as it was.
- Deleting a task Leo knows about hides it here and tells Leo at the next
  sync; nothing is erased on Leo's side.
- Finished tasks stay under Done until a sync, so Leo always hears of them.
- Leo's note for the day appears above the list and on the sleep screen.
- Before the first sync, anything already on the reader's list is sent up as
  new tasks. To start clean instead, delete `/leo/todo.txt`, `/leo/todo.bak`
  and `/leo/todo.tmp` from the card first. Deleting only `todo.txt` is not
  enough: the reader restores the list from the backup.

## Getting tasks in

Each of these works on its own:

1. **On the reader**: *Add a task* opens the keyboard. End the text with
   `@fri`, `@11-20` or `@2026-11-20` for a due date, and `!` to put it in Today.
2. **From a phone's browser** (until leo.18; since leo.19 the row is gone and the Leo app does this): *Add from phone* opened File Transfer. Choose the hotspot,
   join the reader's WiFi on the phone, and open `http://192.168.4.1/leo`. The
   page also gives the reader the phone's time, which is how it knows the date.
3. **From Leo**: text Leo, or `leo add "Calc II Test 4" --due 11-23` on its
   machine. It reaches the reader at the next sync.
4. **By hand**: add lines to `/leo/inbox.txt` on the card, one task per line.

Everything from outside the reader goes through `/leo/inbox.txt`. The reader
copies those lines into the list, saves the list, and only then removes the
inbox. A task already on the list (same text and date) is not added twice, so
sending something twice, or losing power halfway, does no harm.

## Files on the SD card

| File | What it is |
| --- | --- |
| `/leo/todo.txt` | the list; plain text, safe to edit on a computer |
| `/leo/todo.bak` | the list before the last change |
| `/leo/inbox.txt` | tasks waiting to be merged |
| `/leo/done.txt` | archive of finished tasks, one `date text` line each |
| `/leo/note.txt` | Leo's note from the last sync |
| `/leo/routine.txt` | the week's routine and today's ticks |
| `/leo/routine-log.txt` | ticks from earlier days waiting for a sync |
| `/leo/ui.txt` | appearance (`dark=1`) and the sleep screen (`sleep=private`) |
| `/leo/calendar.txt` | the coming days, as the last sync brought them |
| `/leo/train.txt` | the training program from the last sync |
| `/leo/train-state.txt` | the session in progress |
| `/leo/train-log.txt` | finished sessions waiting for a sync |
| `/leo/apps/<id>.txt` | one app's sheet, from the last sync (see Apps) |
| `/leo/notes/NN.txt` | one note from the phone, in the order shown (see Using it) |
| `/leo/notes-key.txt` | which set of notes is here; missing means ask for them again |
| `/leo/config.txt` | optional; `server=` and `token=` for syncing with Leo, `tz=` for a POSIX timezone rule (default US Central) |

A line of `todo.txt`: `- [ ] MATH 2010 Midterm 2 @2026-11-18 ^k3f9q`. ` *` pins
it to Today, ` >` marks Leo's chosen first move, and `^k3f9q` is Leo's id for
the task (leave it alone). A plain line with no prefix is an open task.

Every save writes a new file, reads it back, and only then swaps it in. If the
write fails the list on the card is left as it was and the screen says so.

## The clock

The X3 and X4 keep time through sleep but lose it when fully powered off. Until
the clock is set the title reads `clock not set`, dates show as plain `11-18`,
and only pinned tasks are in Today; the list itself works the same. The clock is
set by a sync with the phone, or by opening the phone page.

## Installing and going back

Copy the firmware file to the SD card and install it from Settings > System >
SD Card Firmware Update, or use "Custom .bin" at
https://crosspointreader.com/#flash-tools.

To go back to stock CrossPoint, install the official release the same way. If
the reader will not start normally, hold the side Up button while pressing
Power to open the SD-card firmware picker (Down on the X4 Pro and X4 Classic).
Your list stays on the SD card either way.

Do not use Settings > Check for updates on this build: it installs stock
CrossPoint, which has no Leo screen.

## Versions

The firmware's version is CrossPoint's, with Leo's release number after it
(`2.0.0-leo.18`). Each Leo release raises that number by one; the history,
newest first (earlier builds were not numbered in their commits):

| Release | Date | What changed |
| --- | --- | --- |
| leo.23 | 2026-12-23 | Calendar in Apps: the next two weeks from the phone's calendars. A setting, While asleep, that keeps the list off the sleep screen; off until chosen |
| leo.22 | 2026-12-23 | Notes moved from a tab to a tile in Apps, there even before any have arrived. Notes and sheets are found in the reply in place and taken out before the rest is read; the reader tells the phone how much it has room for. Started on the X4; one sync, with a phone that sends no notes. A sync with notes, and the X3, are untested |
| leo.21 | 2026-12-23 | Notes tab. A sync reply is checked and read in place: it took up to four times its size in memory before, which a reply with notes in it would not have survived. The pairing screen names the app's menu as it is now; more room under Leo's line on Today; long page titles take two lines. Flashed to the X4 and started; the Notes tab is checked as drawings and in host tests only |
| leo.20 | 2026-12-20 | Apps replaces System: a grid of icons (Sync, Books, apps, Settings). An app is a sheet of rows in `/leo/apps`, sent by the phone at sync. Flashed and started; the screens were checked as drawings only, and no phone sends apps yet |
| leo.19 | 2026-12-05 | Tabs named as in the app (To-do, Gym); Routine and Gym hidden when the app has them off; "Add from phone" (the Wi-Fi page) left out of System, its code kept |
| leo.18 | 2026-12-02 | Syncs only with the Leo app, over Bluetooth: the Wi-Fi "Sync with Leo" and "Set the clock" rows are gone (breaking for Wi-Fi sync) |
| leo.17 | 2026-12-02 | One Bluetooth layout on the pairing and sync screens, with a `MODE` characteristic; fuller link logging. First end-to-end Bluetooth sync |
| leo.16 | 2026-12-02 | Pairing counts as done only once the key was read; advertising stops when the screen ends |
| leo.15 | 2026-12-01 | Bluetooth peripheral and broadcaster roles: "Pair with phone" and "Sync with phone" |
| leo.14 | 2026-12-01 | No sleeping cat on the first move; the header mark stays |
| leo.13 | 2026-12-01 | Steadier sync, cat drawings, training sessions left open across days |
| leo.12 | 2026-11-17 | Signed sync with Leo |

## Code

| Path | Purpose |
| --- | --- |
| `lib/Leo/LeoTodo.*` | file format, ordering, dates; no device code |
| `src/leo/LeoStore.*` | reading and writing the files |
| `src/leo/LeoSleepScreen.*` | the sleep screen |
| `src/leo/LeoWeb.*`, `src/network/html/LeoPage.html` | the phone page |
| `lib/Leo/LeoRoutine.*` | the routine by weekday, its ticks and log; no device code |
| `lib/Leo/LeoTrain.*` | the training program, progress and log; no device code |
| `lib/Leo/LeoApps.*` | an app's sheet and the apps block of a sync reply; no device code |
| `lib/Leo/LeoCalendar.*` | the coming days from the phone and their block of a sync reply; no device code |
| `lib/Leo/LeoNotes.*` | the notes from the phone and their block of a sync reply; no device code |
| `lib/Leo/LeoLines.h` | reading a reply line by line without copying it |
| `lib/Leo/LeoUi.*`, `LeoCanvas.h` | how every Leo screen is drawn |
| `src/activities/leo/` | the tabbed screen, sync and clock |
| `test/leo_ui` | draws the screens to image files on a computer |
| `lib/EpdFont/scripts/convert-leo-fonts.sh` | builds Leo's typefaces (IBM Plex Sans and Mono) |
| `test/leo_todo`, `test/leo_store` | host tests |
