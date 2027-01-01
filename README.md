# SharpBlunder

A desktop chess opening trainer and analysis board for Linux, written in C++23 with
[SFML 3](https://www.sfml-dev.org/) and [Dear ImGui](https://github.com/ocornut/imgui).
The rules of chess come from [Stockfish](https://stockfishchess.org/), which runs as a child process.

> **Status: work in progress.** The analysis board, the game list, the game analysis, the editor of opening repertoires and practising their cards work.

## Features

Working today:

- Analysis board with the Lichess `cburnett` pieces
- Move pieces by drag and drop or by clicking the piece and then the target square
- Legal moves, check, checkmate and stalemate come from Stockfish
- Draws by the FIDE laws, worked out by the program: insufficient material, fivefold repetition and the 75-move rule
  are shown as the end of the game ("Draw - insufficient material"). Threefold repetition and the 50-move rule are
  shown as a hint that a player can claim the draw. The game can still be played on
- Highlights for the last move, the king in check and the target squares of the selected piece
- Pawn promotion with a choice of the new piece
- Move list in Standard Algebraic Notation (`Nbd7`, `exd6`, `O-O-O`, `Rd8#`), click a move to jump to it
- Variations like on lichess: take a move back and play another one, and the game keeps both. The main line is a
  table, variations are written below the move they belong to (nested ones in parentheses). A right click on a move
  makes its line the main line or deletes it
- Comments, as in PGN: on single moves (a speech bubble next to the move, shown when the mouse rests on it or after a
  click), on a variation (in its header) and on the whole game. A check box shows all of them at once
- Games are read and written as PGN, with variations, comments, the lichess clock and evaluation commands
  (`[%clk ...]`, `[%eval ...]` are kept as they are) and the glyphs (`$1`, `!`, `?`). The PGN button copies the game to
  the clipboard, pastes a game from it, and saves or opens a file. Files go to `~/SharpBlunder/games` by default
- FEN: copy the FEN of the position on the board, and start a game from a FEN. A FEN that cannot be played (no king,
  a pawn on the last rank, the side that is not to move in check) is refused with the reason
- Details of the game as in chess.com (a pencil above the move list): names and ratings of White and Black, result,
  event, place, round, date, time control and how the game ended. They are PGN tags and are saved with the game.
  The date and the time are typed the way people write them and are saved the way the
  [PGN standard](https://en.wikipedia.org/wiki/Portable_Game_Notation) wants them: `24.11.2026` becomes `2026.11.24`,
  and a time control like `15+10` (15 minutes, 10 seconds per move) becomes `900+10` (seconds). Without a unit the
  first number is minutes and the second is seconds, `90 s` and `1h 30min` work too, and a list offers the usual
  controls (Bullet, Blitz, Rapid, Classical)
- The players are shown above and below the board with a picture, name, rating and the pieces they have captured
- Step through the game, flip the board (the labels a-h and 1-8 outside the board turn with it), start a new game
- Live analysis with a second Stockfish process: evaluation bar next to the board and an arrow for the best move.
  The three best moves are listed as rows: a colored dot (how much weaker than the best move), the score and the
  move with the icon of the piece. A click on a row plays the move, a magnifying glass opens the whole line. One line
  says in words who is better ("Equal", "White is slightly better", ...). A check box switches the analysis off
- Name and ECO code of the opening (for example `B90 Sicilian Defense: Najdorf Variation`), found by position, so
  transpositions work too. After the game leaves the book, the last known name stays. The opening is also written
  to the PGN tags `ECO`, `Opening`, `Variation` and `SubVariation`
- The settings page (Einstellungen) changes the language at once and says whether the engine starts switched on. The
  settings are kept in `~/SharpBlunder/settings.json`, which can be edited by hand, too. A file that is broken is kept
  as `settings.json.bak` and the defaults are used
- The colours of the board are chosen on the settings page: brown (the default), green, blue, gray or purple. A small
  board shows each choice, and the board changes at once (`appearance.boardTheme` in `settings.json`)
- The tab "Data" of the settings page shows what the program has stored in `~/SharpBlunder` (the answers of chess.com,
  the game analyses, the files of the analysis board, the opening repertoires and the learning history) with the
  number of files and their size. Each kind can be deleted after a question. The files of the analysis board
  (`games/*.pgn`), the repertoires and the learning history are your own and cannot be restored. Deleting the learning
  history makes every card new again. "Reset settings" sets the settings back to the defaults and deletes no file.
  "Delete everything" deletes the settings and all the data above, after a question that lists the number of files of
  each kind. The log file stays. Only files that the program makes itself are deleted: other files in these folders
  stay, and links are not followed
- The page Training (Training) holds your opening repertoires, one list for White and Black. A repertoire is a graph
  of positions with one move of your own per position and any number of replies of the opponent, so transpositions
  fall together. "New repertoire" makes an empty one, "Import from PGN" reads a PGN file, chosen in the file dialog of the program, or pasted text (for example
  the download of a lichess study): every chapter can be chosen, comments, arrows and circles are ignored, chapters with
  another start position are skipped, and a report says what was imported. If a study has several moves of yours in a
  position, the first one is used and the number of skipped ones is reported. "Edit" opens a board on a
  working copy: every move that is played goes into the copy, and the file is written only with "Save" (Ctrl+S).
  "Undo" (Ctrl+Z) takes back the changes one by one, down to the last save, and "Discard" all of them. A new
  repertoire gets its file with the first save. If you play another move of your own in a position, you are asked
  whether the old one is replaced. The list next to the board shows the moves of the repertoire in the position
  (a click plays one, "Delete" removes it with the line that follows). Changes that are not saved stay when you go
  to another page; going back to the list or ending the program asks what to do with them. They are lost if the
  program is killed or crashes.
  The overview counts new, due and
  learned cards per repertoire. The files are in `~/SharpBlunder/repertoire/` (`repertoires/<id>.json`, and the
  learning history in `reviews/<device>.jsonl`, one file per device), so that the folder can be synchronised, e.g.
  with Nextcloud. "Practice" asks the due cards of a
  repertoire and then the new ones (by default 10 new cards a day over all repertoires, `training.newCardsPerDay`,
  on the General tab of the settings). When they are done, "Learn more" brings a further portion. The program plays the way to
  the position, and you play your move. An arrow shows a new move first; a few cards later it is asked without
  help. After a wrong move the arrow shows the right one, and the card comes again until you find it. Only the first
  answer without help goes into the learning history. A click on the board skips the moves that the program plays
- English and German. The language is chosen on the settings page (`auto` follows the system). The chess notation is not translated: moves stay `Nc6` and PGN files always use English tags and values,
  so they work everywhere. Terms such as Remis, Matt and Patt are used in German
- The page My Games (Meine Partien) loads your games from chess.com with its public API, or imports them from PGN or
  JSON, and lists them: result,
  the color you played, opponent, time control, accuracy (as reported by chess.com, if the game was analyzed there),
  number of moves, date and opening. Tabs filter by Bullet, Blitz, Rapid and Daily, a search field looks for opponent
  or opening. The button Analyze opens the game on the analysis page, with your side at the bottom, and a button
  leads back to the list. See [chess.com](#chesscom) below
- The analysis of a game from the list has its own page (Partieanalyse), separate from the analysis board. The
  engine looks at every position of the game, in the background with a progress bar, and the page shows how many
  inaccuracies (`?!`), mistakes (`?`) and blunders (`??`) each side made and the average loss in centipawns. The
  marks are written behind the moves in the list, the evaluation bar shows what the engine said about each position,
  an arrow shows the best move in it (after a bad move, the answer that punishes it; in the game itself, not in
  variations),
  and two buttons jump to the next or the previous mistake. A tutor box writes a short comment on the move on the
  board, for example "Mistake: 2.d4 loses about 13% of the winning chances. Better was 2.exd5." (fixed templates that
  only use what the engine has found; no language model yet). "Try the better move" plays the move of the engine as
  a variation, and "Continue on board" takes the game up to the position to the analysis board, with
  the players and seen from the same side. See [Analysis](#analysis) below
- The analysis board has no tutor and no marks: it is for free analysis, openings and games that you paste
- The search depth is set on the settings page: for the analysis board (the engine stops there, 0 means no limit) and
  for the game analysis
- Sidebar navigation between the pages

Planned, not implemented yet:

- Import and analysis of your games from lichess.org
- Practising whole lines of a repertoire from the start, evaluations of the moves in the list
- Synchronization of the learning data with a server, and an Android app that uses it

## Requirements

- Linux (the engine is started with `fork` and `pipe2`; Windows and macOS are not supported)
- A C++23 compiler with `std::ranges::to` and `std::views::join_with`: GCC 14 or newer
- CMake 3.22 or newer
- SFML **3.x** (Graphics, Window, System)
- OpenGL
- libcurl with TLS support (for the connection to chess.com)
- Stockfish
- An internet connection for the first CMake run, which downloads Dear ImGui 1.91.8, ImGui-SFML 3.0, nlohmann/json 3.11.3 and spdlog 1.15.3

## Building

### Arch Linux / CachyOS

```bash
sudo pacman -S --needed base-devel cmake git sfml stockfish curl
```

The `sfml` package must be version 3.x. Check it with `pacman -Qi sfml`.

### Debian / Ubuntu

The SFML packages of Debian and Ubuntu are version 2.x (Ubuntu 24.04 has 2.6.1), but SharpBlunder needs
SFML 3. Build SFML 3 from source:

```bash
sudo apt install build-essential cmake git g++-14 stockfish libcurl4-openssl-dev \
    libx11-dev libxrandr-dev libxcursor-dev libxi-dev libudev-dev libgl1-mesa-dev libfreetype-dev

git clone --branch 3.0.0 --depth 1 https://github.com/SFML/SFML.git
cmake -S SFML -B SFML/build -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON \
    -DSFML_BUILD_AUDIO=OFF -DSFML_BUILD_NETWORK=OFF -DSFML_BUILD_EXAMPLES=OFF -DSFML_BUILD_DOC=OFF
cmake --build SFML/build -j
sudo cmake --install SFML/build
sudo ldconfig
```

### SharpBlunder

```bash
git clone https://github.com/stwe/SharpBlunder.git
cd SharpBlunder
cmake -B build -DCMAKE_BUILD_TYPE=Release          # on Ubuntu add: -DCMAKE_CXX_COMPILER=g++-14
cmake --build build -j
```

For development, build with `-DCMAKE_BUILD_TYPE=Debug` instead. That sets `SB_DEBUG_BUILD`, which switches on the assertions
and makes the log more talkative (see "Log file and debug build"). Without a build type, or with `Release`, it is not set.

## Running

```bash
./build/SharpBlunder [path/to/stockfish]
```

The Stockfish executable is taken from the first argument. Without an argument, the environment variable
`STOCKFISH` is used, then the path from the settings (`engine.path` in `settings.json`, or the field "Path of
Stockfish" on the tab "Engine" of the settings page), and without any of these the name `stockfish` is looked up in
the `PATH`. If that fails, the program also tries `/usr/games/stockfish`, where the Debian/Ubuntu package installs it.

If Stockfish cannot be started, a small window asks for the path instead of ending the program. The program is
started once to see that it is a chess engine, and then the path is saved. On the settings page, the button "Test"
does the same for the path in the field. A new path is used the next time the program starts. A program that does
not answer like a chess engine is ended after five seconds.

The program finds its images and fonts in the `assets` directory of the source tree. CMake stores the absolute path
of that directory in the executable, so run CMake again if you move the source directory.

### Controls

| Input                                | Action                                         |
|--------------------------------------|------------------------------------------------|
| Drag a piece, or click piece, target | Move                                           |
| Right click                          | Cancel the selection                           |
| `Left` / `Right`                     | One move back / forward                        |
| `Home` / `End`                       | Go to the start / end of the game              |
| `F`                                  | Flip the board                                 |
| `Esc`                                | Close a window                                 |
| `Ctrl` + `Q`                         | Quit, after a question                         |
| Click on a move in the list          | Jump to that position                          |

### The menu and ending the program

A click on "SharpBlunder" above the pages opens the menu: "About SharpBlunder" (license and third-party works),
"Open data folder" (with `xdg-open`) and "Quit". Ending the program, also with the close button of the window, always
asks first. It names what is not saved: a repertoire in the editor, and moves or comments on the analysis board.
"Save and quit" writes them (the board as a new PGN file in `~/SharpBlunder/games/`); a game that was only opened
or taken over and not changed does not count.

## Project layout

```
assets/        piece images (pieces/cburnett), GUI font (fonts), opening names (openings), translations (i18n),
               each with its license
src/core/      chess model without any graphics: Position, Move, Piece, SAN notation, GameState, RulesProvider,
               Score, OpeningBook, DrawRules, TimeControl, PgnTags, Settings, I18n, GameSummary, ChessComParser, GameList,
               Log and Assert (the log file, and the checks of a debug build), DataFiles (the stored data and its removal),
               and for the analysis of a game: Assessment (judges the moves), GameAnalysis (the saved file),
               AnalysisJob (the main line of a game and the run over it), PositionEvaluator (interface), TutorText,
               and for the opening training: Repertoire (graph of positions), RepertoireDraft (working copy
               of the editor), RepertoireStore (JSON files), ReviewLog
               (learning history), Scheduler (Leitner boxes), TrainingSession
               (course of a practice session), StudyImport (PGN of a study), Uuid
src/engine/    Stockfish as a child process (Engine), the rules from Stockfish (StockfishRules), the live
               analysis (Analyzer), the parser for its UCI lines, StockfishEvaluator (one position after the other for
               the analysis of a game) and AnalysisWorker (runs it in a thread)
src/net/       the connection to web servers: HttpClient (interface), CurlHttpClient (libcurl), ChessComClient (the
               games of a user, with a cache), GamesSyncer (does the work in a thread)
src/ui/        window, Dear ImGui layer, navigation, board view, evaluation bar, mouse input, pages (screens/).
               GameBoard is what the pages with a game on a board have in common (board, engine, list of moves).
               The analysis board and the analysis of a game (GameAnalysisScreen) each have a side panel of their own
tests/         test programs, run them with ctest in the build directory
tools/         render_pieces.sh turns the SVG pieces into the PNG files the program loads,
               update_openings.sh builds assets/openings/openings.tsv again from the Lichess data,
               update_translations.sh collects the texts of the program and updates the .po files
```

`core` does not depend on anything else (the parser of chess.com uses nlohmann/json). The rest of the program only knows the `RulesProvider` interface,
so the source of the rules (today Stockfish) can be replaced.

## chess.com

The page My Games uses the [published-data API](https://www.chess.com/news/view/published-data-api) of chess.com.
It needs no account and no token, and only the documented endpoints are used: the list of archives of a user and
the games of a month.

- The requests are made one after the other, never in parallel, and every request has a User-Agent that names the
  program and this repository. When chess.com says that there are too many requests, the program waits and tries
  again a few times.
- chess.com is asked only when you press "Load". Opening the page, Enter in the name field and another period show
  the games that are saved. While it loads, the button is "Cancel".
- The answers are kept in `~/SharpBlunder/chesscom/<user>/`. A month that is over is fetched only once. The latest
  months are asked for again with the `ETag` of the last answer, so nothing is downloaded when nothing has changed.
- The requests use HTTP/1.1. The protection in front of chess.com answered HTTP/2 requests of the program with 403.
  Its rules can change at any time.
- A choice list sets how far back the list reaches: the last 7, 30 or 90 days (the default), the last year, or all
  games. The API delivers whole months, so only the months of that period are fetched. The choice is saved in
  `settings.json`.
- "Import file" reads PGN files or the JSON of a month (Ctrl+click or "Mark all" for several files), "Paste" takes
  the same from the clipboard. Type your user name first: it tells which side you played. The period applies to
  imported games, too.
- Games of variants (for example Chess960) cannot be shown and are skipped. The page says how many.
- The user name is set on the settings page. It is only the default of the text field on My Games: another
  name can be typed there for one session.
- The list has two columns of accuracy: "chess.com" shows what chess.com has calculated (only for games that were
  analyzed there), "SharpBlunder" shows the numbers of the program's own analysis of the game. A magnifying glass at
  the end of a row opens that analysis; it is blue if the game has been analyzed.

### If "Load" is refused: download the games with a script

This Python script saves one JSON file per month in the folder `chess_archives`. Set your user name and your contact
address, install `requests`, run it, and read the files with "Import file". A second run fetches only the months that
are missing, and the latest one.

```python
import json
import os
import time
import requests

USERNAME = "your-name"  # your user name at chess.com, in lower case
OUTPUT_DIR = "chess_archives"
HEADERS = {
    "User-Agent": "chess-tutor/1.0 (username: your-name; contact: you@example.com)",
    "Accept": "application/json",
}

os.makedirs(OUTPUT_DIR, exist_ok=True)

session = requests.Session()
session.headers.update(HEADERS)

archives_resp = session.get(
    f"https://api.chess.com/pub/player/{USERNAME}/games/archives",
    timeout=20,
)
archives_resp.raise_for_status()
archives = archives_resp.json().get("archives", [])

for i, archive_url in enumerate(archives):
    # Jahr und Monat aus der URL extrahieren (z. B. .../games/2026/12)
    parts = archive_url.rstrip("/").split("/")
    year, month = parts[-2], parts[-1]
    filepath = os.path.join(OUTPUT_DIR, f"{year}-{month}.json")

    is_latest = i == len(archives) - 1
    if os.path.exists(filepath) and not is_latest:
        print(f"Übersprungen (bereits vorhanden): {filepath}")
        continue

    resp = session.get(archive_url, timeout=20)
    if resp.status_code == 403:
        raise RuntimeError(f"403 bei {archive_url} – User-Agent, Header oder IP/VPN prüfen.")
    resp.raise_for_status()

    data = resp.json()
    with open(filepath, "w", encoding="utf-8") as f:
        json.dump(data, f, ensure_ascii=False, indent=2)

    games_count = len(data.get("games", []))
    print(f"Gespeichert: {filepath} ({games_count} Partien)")
    time.sleep(0.5)
```

SharpBlunder is not affiliated with or endorsed by chess.com. It uses neither its name as a feature name nor its
logos, pieces, avatars or other design.

## Analysis

How the moves of a game are judged:

- The engine (Stockfish, in a process of its own) evaluates every position of the main line to the depth from the
  settings. The score of a position is how good it is when both sides play their best.
- A move costs what the score loses between the position before and the position after it, from the point of view
  of the side that moved. It is measured as the part of the chance to win that is lost, not in centipawns: the same
  loss counts for more in an equal position than in a position that is decided anyway. The chance to win is worked
  out with the formula that lichess.org publishes on its page about accuracy:
  `win % = 50 + 50 * (2 / (1 + exp(-0.00368208 * centipawns)) - 1)`.
- A loss of 5, 10 or 15 percentage points is an inaccuracy, a mistake or a blunder. These limits are the ones that
  lichess.org is said to use on its scale from -1 to +1 (0.1, 0.2, 0.3). They come from posts of its users, not from a
  document. The code of SharpBlunder is its own: nothing was taken from the source code of lichess.org.
- The average loss in centipawns uses scores and losses that are cut at 1000, so that one move into a mate does not
  spoil the number. The numbers will not be the same as on other sites: the engine, its version and the depth are
  different.
- The accuracy of a side is worked out from the winning chances that its moves lost: each move with the formula of
  lichess.org, and the game as the mean of the arithmetic and the harmonic mean of the moves. It is simpler than what
  other sites do, and the numbers differ from theirs.
- An analysis is kept in `~/SharpBlunder/analysis/<source>/<id>.json` with the engine, the depth, the moves and the
  evaluations. It is checked when it is read, and it is used again only if it is for the same game and at least as
  deep as the setting. You can delete the folder at any time.

## Log file and debug build

The program writes a log, so that a developer can see what it does with the outside world and why something failed.

- **Where:** `~/SharpBlunder/logs/sharpblunder.log`. At 1 MB the file is renamed and a new one is begun, and the two
  newest older files are kept. If the program is started from a terminal, the same lines also appear there, in colours.
  If the file cannot be made (a folder that may not be written to), the program starts anyway and says so on the console.
- **Level:** `info` in a normal build and `debug` in a debug build. The environment variable `SHARPBLUNDER_LOG` changes it
  without another build: `trace`, `debug`, `info`, `warn`, `error`, `critical` or `off`, for example
  `SHARPBLUNDER_LOG=debug ./SharpBlunder`. `trace` adds every line that goes to and comes from Stockfish.
- **What is in it:**
  - chess.com: every fetch with its result (number of games, months downloaded or taken from the cache, time), every
    request with the HTTP status, the size and the time, "too many requests" with the waiting time, failed requests,
    addresses in the list of archives that are ignored, and cache files that are broken.
  - Files and folders: the data folder, the settings (read, saved, broken file kept as `.bak`), saved analyses, and
    what the page "Data" deletes. Every failure to write or to make a folder.
  - The engine: where Stockfish is looked for, that it started, a path that does not work, an engine that ends, and the
    start, the end and the failure of the analysis of a game.
  - The program itself: start and end, the language, and a change of page (level `debug`).
- **What is not in it:** moves and positions of games, the content of PGN files and the answers of servers. A line is
  always one line: control characters in a text (a line break in a user name, say) are replaced, and a very long text is
  shortened.
- **Privacy:** the file can contain the user name of chess.com and paths in your home folder. Look at it before you send
  it to somebody.

In the code, `core::Log` (`Log::Info("Fetched {} games", n)`) writes the lines. The format is the one of `std::format`,
and a message below the level is not even formatted. The library behind it (spdlog) is used in `Log.cpp` only. The
tests do not start the log, so they write no files.

`SB_ASSERT(condition, "text")` checks what must be true in a correct program (an index inside the board, a node that
belongs to the game). It exists in a debug build only: there a false condition is written to the log (level
`critical`) and to the console, and the program ends with `abort()`, so a debugger stops at the place. In every other
build the macro is empty and the condition is not evaluated, so it must have no side effect. Things that can happen in
a working program (no network, a missing file, a name that a user typed) are no assertions: they are handled and logged.

## Translations

Every text that the user sees is written in English in the source code, as `tr("Save")`. The translations are
`assets/i18n/<code>.po` files in the format of GNU gettext (the program reads them itself and does not use the gettext
library, so the language can be changed while it runs). To translate or to add a language:

1. `tools/update_translations.sh` collects the texts into `assets/i18n/sharpblunder.pot` and updates every `.po` file
   (needs GNU gettext)
2. A new language: `msginit --no-translator -i assets/i18n/sharpblunder.pot -l <code> -o assets/i18n/<code>.po`, and
   set the header `X-Native-Name` to the name of the language in that language
3. Translate the entries with an editor such as Poedit. Entries that are marked `fuzzy` or are empty are not used

Not translated on purpose: chess notation (`Nc6`), PGN tags and values, and the names of openings. A text with
values uses places like `{}` or `{0}`, as in `tr_format("Depth {}", depth)`; a translation may change their order.

## Code style

The formatting is defined in `.clang-format`, the naming rules are in `.clang-tidy`. In short:

- Types and methods in `CamelCase`, global functions in `lower_case`, functions in anonymous namespaces in `CamelCase`
- Enum constants and constants in `UPPER_CASE`, namespaces in `lower_case`
- Parameters start with `t_`, members with `m_`
- Every class, method and function has a Doxygen comment

## License

SharpBlunder is free software under the **GNU General Public License, version 3 or (at your option) any later
version**. See [LICENSE.md](LICENSE.md).

It uses these third-party works, which keep their own licenses:

| Work                                                       | License            | Where                               |
|------------------------------------------------------------|--------------------|-------------------------------------|
| Piece set `cburnett` by Colin M. L. Burnett (via Lichess)  | GPL 2 or later     | `assets/pieces/cburnett`            |
| Font Roboto Medium by Christian Robertson                  | Apache License 2.0 | `assets/fonts`                      |
| [Opening names](https://github.com/lichess-org/chess-openings) by Lichess | CC0        | `assets/openings`                   |
| [SFML](https://www.sfml-dev.org/)                          | zlib/libpng        | linked, installed on your system    |
| [Dear ImGui](https://github.com/ocornut/imgui)             | MIT                | downloaded by CMake                 |
| [ImGui-SFML](https://github.com/SFML/imgui-sfml)           | MIT                | downloaded by CMake                 |
| [nlohmann/json](https://github.com/nlohmann/json)          | MIT                | downloaded by CMake                 |
| [spdlog](https://github.com/gabime/spdlog)                 | MIT                | downloaded by CMake                 |
| [libcurl](https://curl.se/libcurl/)                        | curl (MIT-like)    | linked, installed on your system    |
| [Stockfish](https://stockfishchess.org/)                   | GPL 3              | separate program, not included      |
