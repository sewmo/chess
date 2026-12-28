# chess

Two-player chess on one computer, in C and SDL2.

**Created:** February 2026 or earlier  
**Last changed:** February 2026 or earlier

## About

Pieces are dragged with the mouse, and the squares a piece can move to are highlighted. The game first generates every move a piece could make, then plays each one on the board and removes those that leave its own king in check. If a side in check has no moves left, it's checkmate.

Castling on the king's side works. Messages about turns, castling and checkmate appear in the terminal.

## Tools and libraries

- GCC
- [SDL2](https://www.libsdl.org), SDL2_image and SDL2_mixer

## Building

```
gcc src/main.c -o main $(pkg-config --cflags --libs sdl2 SDL2_image SDL2_mixer)
```

## Assets

The artwork and sounds aren't included, because their licenses aren't confirmed. The game needs these files:

| Files | Content |
|---|---|
| `assets/sprites/<piece>-<colour>.png` | `pawn`, `king`, `rook`, `queen`, `knight` and `bishop`, each in `w` and `b` |
| `sounds/<name>.wav` | `move`, `capture`, `castle`, `illegal`, `check`, `end` and `start`. Optional |

## Usage

```
$ ./main
```

| Input | Action |
|---|---|
| Mouse | Drag a piece |
| R | Reset the board |
| Q | Quit |

## To do

- En passant, promotion and castling on the queen's side.
- Stalemate, draws and resigning.
- A win screen, timers and turning the board.

## Known bugs

- Castling is allowed while in check, and through an attacked square.
- Resetting the board doesn't reset whose turn it is or the list of legal moves.
- The move lists are cleared before their size is set, which can crash the game at the start.

## License

MIT, see [LICENSE](LICENSE).

Code by [sewmo](https://github.com/sewmo). Claude wrote this README and set up the repository.
