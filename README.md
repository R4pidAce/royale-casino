# Royale Casino

© 2026 Craig Dun. All rights reserved.

A futuristic casino with three games: **Blackjack**, **Roulette** and **Texas Hold'em poker**.
All game rules, shuffling, payouts, the poker bots and the strategy simulator are written in
**C++17**. The C++ program also hosts a small local web server, and the tables are a
**JavaScript/CSS** client with a neon sci-fi design, animated cards, chips, a spinning wheel and sound.
Use the menu tabs at the top (or `Alt`+`1`-`4`) to switch between the lobby and the games.

## Features

- Plays in its own **native window** (an embedded Edge WebView2 view), no browser needed
- **Blackjack**: 1-8 decks, hit / stand / double / split (up to 4 hands) / late surrender, insurance,
  3:2 or 6:5, S17 or H17, Hi-Lo card counter, basic-strategy hints, simulator that shows the house edge
- **Roulette**: European single-zero wheel with a canvas-animated wheel and ball, the full betting table
  (straight, split, street, corner, six line, trio, columns, dozens, even-money), undo / rebet / double,
  hot and cold numbers. The server validates every bet against the real table layout.
- **Texas Hold'em**: no-limit against 1-4 computer players with blinds, all-ins and correct side pots.
  The bots estimate their winning chances with Monte Carlo simulation, and you get a live win-probability meter.
- Statistics for every game, keyboard shortcuts, synthesised sound effects, responsive layout

## Play online

The same game also runs as a **website**: the C++ engines are compiled to WebAssembly, so it needs no backend.
Run `.\scripts\build-web.ps1 -Serve` to preview it, and see **[DEPLOY.md](DEPLOY.md)** for publishing it with a free host and your own domain.

## Play on Windows

Double-click **`build\Blackjack.exe`** (or `Play Blackjack.bat`, which builds first if needed).
Keep the `web` folder and `WebView2Loader.dll` next to the exe; copy the whole `build` folder
to move the game. Create a desktop shortcut to `Blackjack.exe` if you like.

Requires the Microsoft Edge WebView2 Runtime, which ships with Windows 10/11. If it is missing,
the game falls back to your default browser.

## Project layout

```
Blackjack/
├── Play Blackjack.bat    Double-click launcher (builds first if needed)
├── CMakeLists.txt        CMake build (engine library, game, console build, tests)
├── assets/               App icon (icon.ico) and its resource script
├── third_party/WebView2/ Microsoft WebView2 SDK header and loader DLL
├── DEPLOY.md             How to publish the website
├── deploy/               Extra files copied into the website (_headers)
├── scripts/
│   ├── build-web.ps1/.sh Build the website (WebAssembly) into dist/
│   ├── serve-web.js      Local preview server for dist/
│   ├── build.ps1         Build with g++ (no CMake needed); -Test and -Run switches
│   ├── run.ps1           Build if necessary, then start the game
│   └── make_icon.js      Regenerates assets/icon.ico (Node.js)
├── src/                  C++ sources
│   ├── card.*, hand.*    Cards, the shuffled shoe, hand totals
│   ├── rules.hpp         Blackjack table rules
│   ├── game.*            Blackjack round state machine and payouts
│   ├── strategy.*        Basic strategy advisor
│   ├── simulator.*       Automated strategy simulation
│   ├── roulette.*        Roulette engine and bet validation
│   ├── poker_eval.*      Poker hand evaluator and equity estimator
│   ├── poker.*           Texas Hold'em engine, side pots and bot AI
│   ├── errors.hpp        Shared GameError type
│   ├── request.hpp       Request/response types and query parsing
│   ├── wasm_main.cpp     WebAssembly entry point (website build)
│   ├── json.hpp          Tiny JSON writer
│   ├── http_server.*     Minimal loopback HTTP server (Winsock / POSIX sockets)
│   ├── api*.             REST endpoints (api.cpp blackjack, api_games.cpp roulette + poker)
│   ├── window_win.*      Native Win32 window hosting WebView2
│   └── main.cpp          Entry point
├── tests/
│   └── test_engine.cpp   Engine tests (rigged decks, side pots, random-play fuzz)
└── web/                  Game interface (HTML/CSS/JavaScript)
    ├── index.html        Shell with the menu tabs
    ├── css/              theme, cards, lobby, blackjack, roulette, poker
    └── js/
        ├── main.js       Router for the menu tabs
        ├── api.js, ui.js, cards.js, sound.js   Shared helpers
        └── games/        lobby.js, blackjack.js, roulette.js, poker.js
```

## Build (Windows)

Requires a C++17 compiler, for example
`winget install BrechtSanders.WinLibs.POSIX.UCRT`.

```powershell
.\scripts\build.ps1 -Test     # build everything and run the engine tests
.\scripts\run.ps1             # start the game
```

This produces, in `build\`:

| File | Purpose |
| --- | --- |
| `Blackjack.exe` | The game in a native window (no console) |
| `blackjack-cli.exe` | Same program with a console: `--simulate`, `--help`, `--browser` |
| `test_engine.exe` | Engine tests |

With CMake:

```powershell
cmake -S . -B build-cmake -G "MinGW Makefiles"
cmake --build build-cmake
```

### Command-line options

| Option | Meaning |
| --- | --- |
| `--window` | Play in a native window (default for `Blackjack.exe`) |
| `--browser` | Play in your web browser (default for `blackjack-cli.exe`) |
| `--no-browser` | Only run the server; open the printed URL yourself |
| `--port <n>` | HTTP port (default: first free port from 8080) |
| `--web <dir>` | Location of the web client |
| `--simulate <n>` | Simulate `n` rounds of basic strategy and exit |
| `--decks <n>` / `--h17` | Rules used by the simulation / initial table |

Example: `.\build\blackjack-cli.exe --simulate 1000000 --decks 6`

## HTTP API

The server only listens on `127.0.0.1`. All amounts are integer cents.

| Endpoint | Description |
| --- | --- |
| `GET /api/state`, `POST /api/bet`, `insurance`, `hit`, `stand`, `double`, `split`, `surrender`, `next`, `reset` | Blackjack |
| `GET /api/simulate?rounds=200000` | Blackjack basic-strategy simulation |
| `GET /api/roulette/state` | Roulette state, history, statistics |
| `POST /api/roulette/spin?bets=17:500;1,2,4,5:200` | Place bets (`numbers:cents`, `;` separated) and spin |
| `POST /api/roulette/reset?bankroll=100000` | New roulette game |
| `GET /api/poker/state` | Poker table state (opponents' cards stay hidden until showdown) |
| `POST /api/poker/new?bots=3&stack=10000` | New poker game |
| `POST /api/poker/deal` | Deal the next hand |
| `POST /api/poker/action?type=raise&amount=300` | `fold`, `check`, `call` or `raise` (amount = total bet this round) |
| `POST /api/poker/step` | Let the bot whose turn it is act |

`POST` requests must send an `X-Requested-With` header so that other websites
cannot drive your local game.

## Controls

| Game | Keys |
| --- | --- |
| Everywhere | `M` sound, `Alt`+`1`-`4` switch tables |
| Blackjack | `Enter` deal, `H` hit, `S` stand, `D` double, `P` split, `R` surrender, `T` hints |
| Roulette | `Enter` spin, `Backspace` undo, `Delete` clear, `1`-`5` pick a chip, right-click removes a chip |
| Poker | `Enter` deal, `F` fold, `C` check / call, `R` raise, `A` all-in |
