#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <assert.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_mixer.h>

#define SQUARE_SIZE 100
#define BOARD_SIZE 64
#define WINDOW_WIDTH 800
#define WINDOW_HEIGHT 800
#define MAX_MOVES 256

/*
1. Castling [DONE]
2. En Passant
3. Stalemates
4. Resigns
5. Draws
6. Board Turning
7. Timers
8. Check Sounds
9. Checkmate Sound
10. Win Screen
*/

typedef enum { HIGHLIGHT_NONE, HIGHLIGHT_SELECTED, HIGHLIGHT_MOVE, HIGHLIGHT_ATTACK } Highlight;
typedef enum { WHITE, BLACK, NO_COLOR } Color;
typedef enum { PAWN, KING, ROOK, QUEEN, KNIGHT, BISHOP, NONE } Type;
typedef enum { NO_FLAG, EN_PASSANT, CASTLE, CAPTURE, MOVE, TWO_STEP } Flags;

typedef struct {
    Color color;
    Type type;
    int movesMade;
} Piece;

typedef struct {
    Piece squares[BOARD_SIZE];
    Highlight highlights[BOARD_SIZE];
} Board;

typedef struct {
    int from;
    int to;
    Flags flag;
} Move;

typedef struct {
    Move moves[MAX_MOVES];
    int count;
} MoveList;

const Type standardRank[] = { ROOK, KNIGHT, BISHOP, QUEEN, KING, BISHOP, KNIGHT, ROOK };

const int rookDirs[4] = {-8, 8, -1, 1};
const int bishopDirs[4] = {-9, 9, -7, 7};
const int queenDirs[8] = {-9, 9, -8, 8, -1, 1, -7, 7};
const int knightOffsets[8] = {-17, -15, -10, -6, 6, 10, 15, 17};
const int kingOffsets[8] = {1, -1, -8, 8, -7, 7, -9, 9};

static const char* spriteFiles[] = {
    "pawn-w.png",   "pawn-b.png",
    "king-w.png",   "king-b.png",
    "rook-w.png",   "rook-b.png",
    "queen-w.png",  "queen-b.png",
    "knight-w.png", "knight-b.png",
    "bishop-w.png", "bishop-b.png",
};

const int TEXTURE_COUNT = sizeof(spriteFiles) / sizeof(spriteFiles[0]);

SDL_Color GetSquareColor(Highlight highlight, int squareIndex);
Piece GetPieceFromMouse(Board* board, int mouseX, int mouseY);
Piece GetPiece(Board* board, int squareIndex);

void GenerateBoard(Board* board);
void RenderBoard(Board* board, SDL_Renderer* renderer, SDL_Texture** textures);

void SetSquareToPiece(Board* board, int squareIndex, Piece piece);
void SetSquareHighlight(Board* board, int squareIndex, Highlight highlight);

void ResetAttackHighlights(Board* board);
void UpdateAttackHighlights(Board* board, MoveList* legalMoves, int squareIndex);
void LoadTextures(SDL_Renderer* renderer, SDL_Texture** textures);
void DestroyTextures(SDL_Texture** textures);
void PollInput(Board* board, bool* gameQuit, bool* mouseDown);

void AppendToMoveList(MoveList* moves, int from, int to, Flags flag);
void GenerateMoveList(Board* board, MoveList* pseudoMoves, MoveList* legalMoves);
void ResetMoveList(MoveList* MoveList);
void FilterMoveList(Board* board, MoveList* pseudoMoves, MoveList* legalMoves);

void GenerateMoves(Board* board, MoveList* pseudoMoves, Piece piece, int squareIndex);

void GenerateSlidingMoves(Board* board, MoveList* pseudoMoves, const int dirs[], int dirsAmount, int squareIndex);
void GeneratePawnMoves(Board* board, MoveList* pseudoMoves, int squareIndex);
void GenerateKnightMoves(Board* board, MoveList* pseudoMoves, int squareIndex);
void GenerateKingMoves(Board* board, MoveList* pseudoMoves, int squareIndex);

bool IsInBounds(int squareIndex);
bool IsMovePossible(MoveList* legalMoves, int from, int to);
bool IsSquareAttacked(Board* board, int squareIndex);
bool IsKingCheckMated(Board* board, MoveList* legalMoves, Color side); 

Flags GetMoveFlag(MoveList* legalMoves, int from, int to);

int GetSquareIndexFromCoords(int x, int y);
int GetTextureIndexFromPiece(Piece piece);
int GetSquareIndexForPiece(Board* board, Type type, Color color);


int main(int argc, char* argv[]) {

    if (SDL_Init(SDL_INIT_EVERYTHING) != 0) {
        fprintf(stderr, "SDL_Init Error: %s\n", SDL_GetError());
        SDL_Quit(); 
        return EXIT_FAILURE;
    }

    if (IMG_Init(IMG_INIT_PNG) != IMG_INIT_PNG) {
        fprintf(stderr, "IMG_Init Error: %s\n", SDL_GetError());
        SDL_Quit(); IMG_Quit();
        return EXIT_FAILURE;
    }

    if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048) < 0) {
        fprintf(stderr, "SDL_mixer error: %s\n", Mix_GetError());
        return EXIT_FAILURE;
    }

    SDL_Window* window = SDL_CreateWindow("Chess", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, WINDOW_WIDTH, WINDOW_HEIGHT, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (window == NULL) {
        fprintf(stderr, "SDL_CreateWindow Error: %s\n", SDL_GetError());
        SDL_Quit(); IMG_Quit();
        return EXIT_FAILURE;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (renderer == NULL) {
        fprintf(stderr, "SDL_CreateRenderer Error: %s\n", SDL_GetError());
        SDL_Quit(); IMG_Quit();
        return EXIT_FAILURE;
    }

    Board chessBoard;
    Piece selectedPiece;
    MoveList pseudoMoves;
    MoveList legalMoves;

    bool gameQuit = false;
    bool mouseDown = false;
    bool pieceSelected = false;

    bool moveHighlight = false;
    bool selectHighlight = false;

    bool whiteTurn = true;

    int mouseX;
    int mouseY;
    int moveHighlightIndex, selectHighlightIndex, selectedPieceIndex;

    Mix_Chunk* moveSound = Mix_LoadWAV("sounds/move.wav");
    Mix_Chunk* captureSound = Mix_LoadWAV("sounds/capture.wav");
    Mix_Chunk* castleSound = Mix_LoadWAV("sounds/castle.wav");
    Mix_Chunk* illegalSound = Mix_LoadWAV("sounds/illegal.wav");
    Mix_Chunk* checkSound = Mix_LoadWAV("sounds/check.wav");
    Mix_Chunk* gameEndSound = Mix_LoadWAV("sounds/end.wav");
    Mix_Chunk* gameStartSound = Mix_LoadWAV("sounds/start.wav");

    SDL_Event event;
    SDL_Texture* gameTextures[TEXTURE_COUNT];

    LoadTextures(renderer, gameTextures);

    ResetMoveList(&pseudoMoves);
    ResetMoveList(&legalMoves);

    GenerateBoard(&chessBoard);

    GenerateMoveList(&chessBoard, &pseudoMoves, &legalMoves);

    Mix_PlayChannel(-1, gameStartSound, 0);

    while (!gameQuit) {
        PollInput(&chessBoard, &gameQuit, &mouseDown);
        SDL_GetMouseState(&mouseX, &mouseY);
        SDL_RenderClear(renderer);
        RenderBoard(&chessBoard, renderer, gameTextures);

        // Placing a piece
        if (!mouseDown && pieceSelected) {
            int squareX = mouseX / SQUARE_SIZE;
            int squareY = mouseY / SQUARE_SIZE;

            if (selectHighlight) {
                SetSquareHighlight(&chessBoard, selectHighlightIndex, HIGHLIGHT_NONE);
                selectHighlight = false;
            }

            pieceSelected = false;

            int squareIndex = GetSquareIndexFromCoords(squareX, squareY);

            if (IsMovePossible(&legalMoves, selectedPieceIndex, squareIndex)) {
                
                if (GetPiece(&chessBoard, squareIndex).type == NONE) {
                    Mix_PlayChannel(-1, moveSound, 0);
                } else {
                    Mix_PlayChannel(-1, captureSound, 0);
                }

                selectedPiece.movesMade++;
                SetSquareToPiece(&chessBoard, squareIndex, (Piece){selectedPiece.color, selectedPiece.type, selectedPiece.movesMade});
                SetSquareHighlight(&chessBoard, squareIndex, HIGHLIGHT_MOVE);
                ResetAttackHighlights(&chessBoard);

                printf("INFO: Amount of moves this piece has done: %d\n", selectedPiece.movesMade);

                // Execute additional castling logic
                printf("INFO: Move Flag: %d\n", GetMoveFlag(&legalMoves, selectedPieceIndex, squareIndex));

                if (GetMoveFlag(&legalMoves, selectedPieceIndex, squareIndex) == CASTLE) {
                    
                    Piece adjacentPiece = GetPiece(&chessBoard, squareIndex+1);
                    if (adjacentPiece.type == ROOK) {
                        SetSquareToPiece(&chessBoard, squareIndex-1, (Piece){adjacentPiece.color, adjacentPiece.type, adjacentPiece.movesMade});
                        SetSquareToPiece(&chessBoard, squareIndex+1, (Piece){NO_COLOR, NONE, 0});
                        printf("GAME: Castled!\n");
                        Mix_PlayChannel(-1, castleSound, 0);
                    }
                }

                ResetMoveList(&pseudoMoves);
                ResetMoveList(&legalMoves);

                GenerateMoveList(&chessBoard, &pseudoMoves, &legalMoves);

                if (IsKingCheckMated(&chessBoard, &legalMoves, BLACK)) {
                    Mix_PlayChannel(-1, gameEndSound, 0);
                    printf("GAME: White has checkmated black's king!\n");
                    printf("GAME: White has won the game by checkmate!\n");
                    break;
                } else if (IsKingCheckMated(&chessBoard, &legalMoves, WHITE)) {
                    Mix_PlayChannel(-1, gameEndSound, 0);
                    printf("GAME: Black has checkmated white's king!\n");
                    printf("GAME: Black has won the game by checkmate!\n");
                    break;
                }
                
                moveHighlight = true;
                moveHighlightIndex = GetSquareIndexFromCoords(squareX, squareY);

                if (whiteTurn) { printf("GAME: Black's turn!\n"); }
                else { printf("GAME: White's turn!\n"); }
                whiteTurn = !whiteTurn;

            } else {
                SetSquareToPiece(&chessBoard, selectedPieceIndex, selectedPiece);
                ResetAttackHighlights(&chessBoard);
                Mix_PlayChannel(-1, illegalSound, 0);
            }
        }

        // Select a piece
        if (mouseDown && !pieceSelected) {
            selectedPiece = GetPieceFromMouse(&chessBoard, mouseX, mouseY);

            if ((whiteTurn && selectedPiece.color == WHITE) || (!whiteTurn && selectedPiece.color == BLACK)) {
                selectedPieceIndex = GetSquareIndexFromCoords(mouseX / SQUARE_SIZE, mouseY / SQUARE_SIZE);

                if (moveHighlight) {
                    SetSquareHighlight(&chessBoard, moveHighlightIndex, HIGHLIGHT_NONE);
                    moveHighlight = false;
                }

                if (selectedPiece.type != NONE) { 
                    pieceSelected = true;
                    UpdateAttackHighlights(&chessBoard, &legalMoves, selectedPieceIndex);
                    SetSquareToPiece(&chessBoard, selectedPieceIndex, (Piece){ BLACK, NONE });
                    SetSquareHighlight(&chessBoard, selectedPieceIndex, HIGHLIGHT_SELECTED);
                    selectHighlight = true;
                    selectHighlightIndex = GetSquareIndexFromCoords(mouseX / SQUARE_SIZE, mouseY / SQUARE_SIZE);
                }

            } 

        } 

        if (pieceSelected) {
            SDL_Rect mouseRect = { mouseX - SQUARE_SIZE / 2, mouseY - SQUARE_SIZE / 2, SQUARE_SIZE, SQUARE_SIZE };
            SDL_RenderCopy(renderer, gameTextures[GetTextureIndexFromPiece(selectedPiece)], NULL, &mouseRect);
        }

        SDL_RenderPresent(renderer);
    }

    DestroyTextures(gameTextures);

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);

    SDL_Quit();
    IMG_Quit();

    return EXIT_SUCCESS;
}

bool IsInBounds(int squareIndex) {
    if (squareIndex < 0 || squareIndex > 63) {
        return false;
    }
    return true;
}

Piece GetPieceFromMouse(Board* board, int mouseX, int mouseY) {
    int squareX = mouseX / SQUARE_SIZE;
    int squareY = mouseY / SQUARE_SIZE;

    int squareIndex = squareY * 8 + squareX;

    if (!IsInBounds(squareIndex)) {
        fprintf(stderr, "WARNING: Attempt to read out of bounds coordinates!\n");
        return (Piece){BLACK, NONE};
    }

    return board->squares[squareIndex];
}

Piece GetPiece(Board* board, int squareIndex) {
    if (!IsInBounds(squareIndex)) {
        fprintf(stderr, "WARNING: Attempt to read out of bounds coordinates!\n");
        return (Piece){BLACK, NONE};    
    }

    return board->squares[squareIndex];
}

void GenerateBoard(Board* board) {
    // Clear Board
    for (int i = 0; i < BOARD_SIZE; i++) {
        board->squares[i] = (Piece){NO_COLOR, NONE, 0};
        board->highlights[i] = HIGHLIGHT_NONE;
    }

    // Backranks
    for (int i = 0; i < 8; i++) {
        board->squares[i] = (Piece){BLACK, standardRank[i], 0};
        board->squares[i+8] = (Piece){BLACK, PAWN, 0};
        board->squares[56 + i] = (Piece){WHITE, standardRank[i], 0};
        board->squares[48 + i] = (Piece){WHITE, PAWN, 0};
    }
}

void RenderBoard(Board* board, SDL_Renderer* renderer, SDL_Texture** textures) {
    for (int i = 0; i < BOARD_SIZE; i++) {
        SDL_Color squareColor = GetSquareColor(board->highlights[i], i);
        SDL_Rect squareRect = {(i % 8) * SQUARE_SIZE, (i / 8) * SQUARE_SIZE, SQUARE_SIZE, SQUARE_SIZE};
        SDL_SetRenderDrawColor(renderer, squareColor.r, squareColor.g, squareColor.b, squareColor.a);
        SDL_RenderFillRect(renderer, &squareRect);
        SDL_Rect pieceRect = {(i % 8) * SQUARE_SIZE, (i / 8) * SQUARE_SIZE, SQUARE_SIZE, SQUARE_SIZE};
        Piece currPiece = GetPiece(board, i);
        if (currPiece.type == NONE) continue;
        SDL_RenderCopy(renderer, textures[GetTextureIndexFromPiece(currPiece)], NULL, &pieceRect);
    }
}

void GenerateMoveList(Board* board, MoveList* pseudoMoves, MoveList* legalMoves) {
    printf("INFO: Generating pseudo moves list...\n");
    for (int i = 0; i < BOARD_SIZE; i++) {
        GenerateMoves(board, pseudoMoves, board->squares[i], i);
    }

    printf("INFO: Filtering pseudo moves into legal moves...\n");
    FilterMoveList(board, pseudoMoves, legalMoves);
}

void GenerateMoves(Board* board, MoveList* pseudoMoves, Piece piece, int squareIndex) {
    switch (piece.type) {
        case PAWN: GeneratePawnMoves(board, pseudoMoves, squareIndex); break;
        case KNIGHT: GenerateKnightMoves(board, pseudoMoves, squareIndex); break;
        case BISHOP: GenerateSlidingMoves(board, pseudoMoves, bishopDirs, 4, squareIndex); break;
        case ROOK: GenerateSlidingMoves(board, pseudoMoves, rookDirs, 4, squareIndex); break;
        case QUEEN: GenerateSlidingMoves(board, pseudoMoves, queenDirs, 8, squareIndex); break;
        case KING: GenerateKingMoves(board, pseudoMoves, squareIndex); break;
        case NONE: break;
        default: break;
    }
}

// Simulate moving the piece, check if king is attacked, undo the movement.
void FilterMoveList(Board* board, MoveList* pseudoMoves, MoveList* legalMoves) {
    for (int i = 0; i < pseudoMoves->count; i++) {
        int fromIndex = pseudoMoves->moves[i].from;
        int toIndex = pseudoMoves->moves[i].to;

        Piece fromPiece = GetPiece(board, fromIndex);
        Piece toPiece = GetPiece(board, toIndex);

        int kingIndex = (fromPiece.type == KING) ? toIndex : GetSquareIndexForPiece(board, KING, fromPiece.color);
       
        // Simulate move
        board->squares[toIndex] = fromPiece;
        board->squares[fromIndex] = (Piece){NO_COLOR, NONE, 0};

        // Is king in check?
        if (!IsSquareAttacked(board, kingIndex)) {
            AppendToMoveList(legalMoves, fromIndex, toIndex, pseudoMoves->moves[i].flag);
        }

        // Undo move
        board->squares[fromIndex] = fromPiece;
        board->squares[toIndex] = toPiece; 
    }
    printf("INFO: Pseudo moves filtered into legal moves!\n");
}

void SetSquareToPiece(Board* board, int squareIndex, Piece piece) {
    if (!IsInBounds(squareIndex)) {
        fprintf(stderr, "WARNING: Attempt to modify out of bounds coordinates!\n");
        return;
    }

    board->squares[squareIndex] = piece;
}

void SetSquareHighlight(Board* board, int squareIndex, Highlight highlight) {
    board->highlights[squareIndex] = highlight;
}

void ResetMoveList(MoveList* moves) {
    for (int i = 0; i < moves->count; i++) {
        moves->moves[i].from = 0;
        moves->moves[i].to = 0;
        moves->moves[i].flag = NO_FLAG;
    } 
    moves->count = 0;
}

void LoadTextures(SDL_Renderer* renderer, SDL_Texture** textures) {
    for (int i = 0; i < TEXTURE_COUNT; i++) {
        char path[64];
        snprintf(path, sizeof(path), "assets/sprites/%s", spriteFiles[i]);
        SDL_Texture* spriteTexture = IMG_LoadTexture(renderer, path);
        if (!spriteTexture) {
            fprintf(stderr, "ERROR: Failed to load %s: %s\n", path, IMG_GetError());
            continue;
        }
        textures[i] = spriteTexture;
        //SDL_DestroyTexture(spriteTexture);
    }
}

void DestroyTextures(SDL_Texture** textures) {
    for (int i = 0; i < TEXTURE_COUNT; i++) {
        SDL_DestroyTexture(textures[i]);
    }
}

void PollInput(Board* board, bool* gameQuit, bool* mouseDown) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_QUIT: {
                *gameQuit = true;
                break;
            }
            case SDL_KEYDOWN: {
                switch (event.key.keysym.sym) {
                    case SDLK_q: {
                        *gameQuit = true;
                        break;
                    }
                    case SDLK_r: {
                        GenerateBoard(board);
                        break;
                    }
                }
                break;
            }
            case SDL_MOUSEBUTTONDOWN: {
                *mouseDown = true;
                break;
            }
            case SDL_MOUSEBUTTONUP: {
                *mouseDown = false;
                break;
            }
        }
    }
}

int GetTextureIndexFromPiece(Piece piece) {
    if (piece.type == NONE) {
        fprintf(stderr, "WARNING: Attempt to get texture index for piece with type none!\n");
        return 0;
    }

    return piece.type * 2 + piece.color;
}

SDL_Color GetSquareColor(Highlight highlight, int squareIndex) {
    SDL_Color color;
    bool isLight = (((squareIndex / 8) + (squareIndex % 8)) % 2 == 0);

    if (highlight == HIGHLIGHT_NONE) {
        if (!isLight) { color.r = 237; color.g = 214; color.b = 176; color.a = 255;} 
        else { color.r = 161; color.g = 111; color.b = 92; color.a = 255; }
    } else if (highlight == HIGHLIGHT_SELECTED) {
        color.r = 246; color.g = 235; color.b = 114; color.a = 255;
    } else if (highlight == HIGHLIGHT_MOVE) {
        color.r = 220; color.g = 195; color.b = 75; color.a = 255;
    } else if (highlight == HIGHLIGHT_ATTACK && !isLight) {
        color.r = 255; color.g = 100; color.b = 75; color.a = 255;
    } else if (highlight == HIGHLIGHT_ATTACK && isLight) {
        color.r = 150; color.g = 50; color.b = 25; color.a = 255;
    }
    
    return color;
}

void GeneratePawnMoves(Board* board, MoveList* pseudoMoves, int squareIndex) {
    Piece thisPiece = GetPiece(board, squareIndex);
    int dir = (thisPiece.color == WHITE) ? -8 : 8;

    if (!IsInBounds(squareIndex + dir)) return;

    // Vertical Movement
    if (GetPiece(board, squareIndex + dir).type == NONE) {
        AppendToMoveList(pseudoMoves, squareIndex, squareIndex + dir, MOVE);

        bool firstMove = (thisPiece.color == WHITE && squareIndex >= 48 && squareIndex <= 55) || (thisPiece.color == BLACK && squareIndex >= 8 && squareIndex <= 15);
        int twoStepSquare = squareIndex + dir + dir;
        if (firstMove && IsInBounds(twoStepSquare)) {
            if (GetPiece(board, twoStepSquare).type == NONE) {
                AppendToMoveList(pseudoMoves, squareIndex, twoStepSquare, TWO_STEP);
            }
        }
    }

    // Diagonal Captures
    int diagonals[2];
    if (thisPiece.color == WHITE) { 
        diagonals[0] = -9; 
        diagonals[1] = -7; 
    }
    else {
        diagonals[0] = 9; 
        diagonals[1] = 7; 
    }

    for (int i = 0; i < 2; i++) {
        int checkIndex = squareIndex + diagonals[i];

        if (abs((squareIndex % 8) - (checkIndex % 8)) != 1) continue;
        if (!IsInBounds(checkIndex)) continue;

        Piece diagonal = GetPiece(board, checkIndex);
        if (diagonal.type != NONE && diagonal.color != thisPiece.color) {
            AppendToMoveList(pseudoMoves, squareIndex, checkIndex, CAPTURE);
        }
    }

    // En Passant

    for (int i = -1; i <= 1; i += 2) {

        Piece adjacent = GetPiece(board, squareIndex + i);

    }

}

void GenerateSlidingMoves(Board* board, MoveList* pseudoMoves, const int dirs[], int dirsAmount, int squareIndex) {
    Piece thisPiece = GetPiece(board, squareIndex);

    for (int i = 0; i < dirsAmount; i++) {
        int checkIndex = squareIndex;

        while (true) {
            int prevIndex = checkIndex;
            checkIndex += dirs[i];

            if (abs((checkIndex % 8) - (prevIndex % 8)) > 1) break;

            if (!IsInBounds(checkIndex)) break;

            Piece pieceToCheck = GetPiece(board, checkIndex);

            if (pieceToCheck.type != NONE) {
                if (pieceToCheck.color == thisPiece.color) {
                    break;
                } else {
                    AppendToMoveList(pseudoMoves, squareIndex, checkIndex, CAPTURE);
                    break;
                }
            } 

            AppendToMoveList(pseudoMoves, squareIndex, checkIndex, MOVE);
        }
    }
}

void GenerateKnightMoves(Board* board, MoveList* pseudoMoves, int squareIndex) {
    Piece thisPiece = GetPiece(board, squareIndex);

    for (int i = 0; i < 8; i++) {
        int checkIndex = squareIndex + knightOffsets[i];

        if (!IsInBounds(checkIndex)) continue;

        if (abs((squareIndex % 8) - (checkIndex % 8)) > 2) continue; 

        Piece pieceToCheck = GetPiece(board, checkIndex);

        // Empty
        if (pieceToCheck.type == NONE) {
            AppendToMoveList(pseudoMoves, squareIndex, checkIndex, MOVE);
            continue;
        }

        // Enemy Piece
        if (pieceToCheck.color != thisPiece.color) {
            AppendToMoveList(pseudoMoves, squareIndex, checkIndex, CAPTURE);
            continue;
        }
    }
}

void GenerateKingMoves(Board* board, MoveList* pseudoMoves, int squareIndex) {
    Piece thisPiece = GetPiece(board, squareIndex);

    for (int i = 0; i < 8; i++) {
        int checkIndex = squareIndex + kingOffsets[i];

        if (!IsInBounds(checkIndex)) continue;

        if (abs((squareIndex % 8) - (checkIndex % 8)) > 1) continue;

        Piece pieceToCheck = GetPiece(board, checkIndex);

        // Empty
        if (pieceToCheck.type == NONE) {
            AppendToMoveList(pseudoMoves, squareIndex, checkIndex, MOVE);
            continue;
        }

        // Enemy Piece
        if (pieceToCheck.type != NONE && pieceToCheck.color != thisPiece.color) {
            AppendToMoveList(pseudoMoves, squareIndex, checkIndex, CAPTURE);
            continue;
        }
    }

    // Castling
    if (GetPiece(board, squareIndex).movesMade == 0 && GetPiece(board, squareIndex+3).movesMade == 0) {
        if (GetPiece(board, squareIndex + 1).type == NONE && GetPiece(board, squareIndex + 2).type == NONE && GetPiece(board, squareIndex + 3).type == ROOK) {
            AppendToMoveList(pseudoMoves, squareIndex, squareIndex + 2, CASTLE);
        }
    }
}

void AppendToMoveList(MoveList* moves, int from, int to, Flags flag) {
    if (moves->count >= MAX_MOVES) {
        fprintf(stderr, "WARNING: Cannot append further to move list!\n");
        return;
    }
    
    moves->moves[moves->count].from = from;
    moves->moves[moves->count].to = to;
    moves->moves[moves->count].flag = flag;
    moves->count++;
}

void ResetAttackHighlights(Board* board) {
    for (int i = 0; i < BOARD_SIZE; i++) {
        if (board->highlights[i] == HIGHLIGHT_ATTACK) {
            board->highlights[i] = HIGHLIGHT_NONE;
        }
    }
}

void UpdateAttackHighlights(Board* board, MoveList* legalMoves, int squareIndex) {
    for (int i = 0; i < legalMoves->count; i++) {
        if (legalMoves->moves[i].from == squareIndex) {
            board->highlights[legalMoves->moves[i].to] = HIGHLIGHT_ATTACK;
        }
    }
}

int GetSquareIndexFromCoords(int x, int y) {
    int squareIndex = y * 8 + x;
    if (IsInBounds(squareIndex)) return squareIndex;
    assert(false);
    fprintf(stderr, "WARNING: Index was out of bounds, returning garbage value.\n");
    return -1;
}

int GetSquareIndexForPiece(Board* board, Type type, Color color) {
    for (int i = 0; i < BOARD_SIZE; i++) {
        if (board->squares[i].color == color && board->squares[i].type == type) {
            return i;
        }
    }
    assert(false);
    fprintf(stderr, "WARNING: Could not get square index for desired piece! Returning garbage value.\n");
    return -1;
}

bool IsMovePossible(MoveList* legalMoves, int from, int to) {
    for (int i = 0; i < legalMoves->count; i++) {
        if (legalMoves->moves[i].from == from && legalMoves->moves[i].to == to) {
            return true;
        }
    }
    return false;
}

bool IsSquareAttacked(Board* board, int squareIndex) {
    Piece thisPiece = GetPiece(board, squareIndex);
    Color attackerColor = (thisPiece.color == WHITE) ? BLACK : WHITE;
    
    // Pawn Checking
    int dir = (attackerColor == WHITE) ? 8 : -8;
    int left = squareIndex + dir - 1;
    int right = squareIndex + dir + 1;

    if (IsInBounds(left) && GetPiece(board, left).type == PAWN && GetPiece(board, left).color == attackerColor) {
        return true;
    }

    if (IsInBounds(right) && GetPiece(board, right).type == PAWN && GetPiece(board, right).color == attackerColor) {
        return true;
    }

    // Knight Checking
    for (int i = 0; i < 8; i++) {
        int checkIndex = squareIndex + knightOffsets[i];

        if (!IsInBounds(checkIndex)) continue;
        if (abs((squareIndex % 8) - (checkIndex % 8)) > 2) continue;

        Piece checkPiece = GetPiece(board, checkIndex);
        if (checkPiece.type == KNIGHT && checkPiece.color == attackerColor) {
            return true;
        }   
    }

    // Sliding Piece Checking
    for (int i = 0; i < 8; i++) {
        int checkIndex = squareIndex;

        while (true) {
            int prevIndex = checkIndex;
            checkIndex += queenDirs[i];

            if (!IsInBounds(checkIndex)) break;
            if (abs((checkIndex % 8) - (prevIndex % 8)) > 1) break;

            Piece checkPiece = GetPiece(board, checkIndex);

            // Skip empty squares
            if (checkPiece.type == NONE) continue;

            // Stop the ray at a friendly piece
            if (checkPiece.color != attackerColor) break;

            bool diagonal = (queenDirs[i] == 7 || queenDirs[i] == 9 || queenDirs[i] == -7 || queenDirs[i] == -9);
            bool straight = (queenDirs[i] == 1 || queenDirs[i] == -1 || queenDirs[i] == 8 || queenDirs[i] == -8);

            if (checkPiece.color == attackerColor) {
                if (checkPiece.type == QUEEN) return true;
                if (diagonal && checkPiece.type == BISHOP) return true;
                if (straight && checkPiece.type == ROOK) return true;
                break;
            }
        }
    }

    // King Checking
    for (int i = 0; i < 8; i++) {
        int checkIndex = squareIndex + kingOffsets[i];

        if (abs((squareIndex % 8) - (checkIndex % 8)) > 1) continue;
        if (!IsInBounds(checkIndex)) continue;

        Piece checkPiece = GetPiece(board, checkIndex);

        if (checkPiece.type == KING && checkPiece.color == attackerColor) {
            return true;
        }
    }

    return false;
}

bool IsKingCheckMated(Board* board, MoveList* legalMoves, Color color) {
    int kingIndex = GetSquareIndexForPiece(board, KING, color);

    // Returns false if there are no legal moves avaliable
    for (int i = 0; i < legalMoves->count; i++) {
        if (GetPiece(board, legalMoves->moves[i].from).color == color) {
            return false;
        }
    }

    // Returns false if king is not attacked
    if (!IsSquareAttacked(board, kingIndex)) {
        return false;
    }

    return true;
}

Flags GetMoveFlag(MoveList* legalMoves, int from, int to) {
    for (int i = 0; i < legalMoves->count; i++) {
        if (legalMoves->moves[i].from == from && legalMoves->moves[i].to == to) {
            return legalMoves->moves[i].flag;
        }
    }
    fprintf(stderr, "WARNING: Could not get move flag for specified move!\n");
    return MOVE;
}
