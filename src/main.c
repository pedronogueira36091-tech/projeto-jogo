#include "raylib.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#define TAMANHO_BLOCO 40
#define LINHAS_MAPA 13
#define COLUNAS_MAPA 15
#define MAX_BOMBAS 5
#define TAMANHO_JOGADOR (TAMANHO_BLOCO - 10)

#define CAMINHO_SPRITE_BOMBA "assets/images/bomb.png"
#define CAMINHO_SOM_EXPLOSAO "assets/sounds/explosion.wav"
#define CAMINHO_SOM_DERROTA "assets/sounds/lose.wav"
#define CAMINHO_SOM_DE_FUNDO "assets/sounds/Super Bomberman - Level 1 (ost snes)(MP3_70K).mp3"

#define CAMINHO_SPRITE_JOGADOR_BAIXO    "assets/images/back-walk.png"
#define CAMINHO_SPRITE_JOGADOR_CIMA     "assets/images/up-walk.png"
#define CAMINHO_SPRITE_JOGADOR_ESQUERDA "assets/images/left-walk.png"
#define CAMINHO_SPRITE_JOGADOR_DIREITA  "assets/images/right-walk.png"

#define CAMINHO_SPRITE_PAREDE      "assets/images/bridge.png"
#define CAMINHO_SPRITE_DESTRUTIVEL "assets/images/breakwall.png"

#define FRAMES_BOMBA 3
#define FRAMES_JOGADOR 3

typedef enum EstadoJogo {
    ESTADO_MENU,
    ESTADO_JOGANDO,
    ESTADO_PAUSADO,
    ESTADO_FIM_DE_JOGO
} EstadoJogo;

typedef enum TipoBloco {
    BLOCO_VAZIO,
    BLOCO_PAREDE,
    BLOCO_DESTRUTIVEL
} TipoBloco;

typedef enum Direcao {
    DIRECAO_BAIXO,
    DIRECAO_CIMA,
    DIRECAO_ESQUERDA,
    DIRECAO_DIREITA
} Direcao;

typedef enum TipoPowerUp {
    POWERUP_BOMBA_EXTRA, // +1 Bomba simultânea
    POWERUP_ALCANCE,     // +1 Alcance da explosão
    POWERUP_VELOCIDADE   // +0.6 Velocidade de movimento
} TipoPowerUp;

typedef struct Posicao {
    float x;
    float y;
} Posicao;

// Nó da Lista Encadeada de Power-ups ativos no mapa
typedef struct NoPowerUp {
    int gridX;
    int gridY;
    TipoPowerUp tipo;
    struct NoPowerUp* prox;
} NoPowerUp;

typedef struct Bomba {
    Posicao pos;
    float temporizador;
    int alcance;
    bool ativa;
    bool explodindo;
    float tempoExplosao;
    int expCima, expBaixo, expEsquerda, expDireita;
    int frameAtual;
    float tempoFrame;
} Bomba;

typedef struct Jogador {
    Posicao pos;
    float velocidade;
    int maxBombas;
    int alcanceBomba;
    bool vivo;
    char nome[32];
    Bomba bombas[MAX_BOMBAS];

    int frameAtual;
    float tempoFrame;
    bool movendo;
    Direcao direcaoAtual;

    KeyboardKey keyUp;
    KeyboardKey keyDown;
    KeyboardKey keyLeft;
    KeyboardKey keyRight;
    KeyboardKey keyBomb;
} Jogador;

typedef struct MapaJogo {
    TipoBloco** matriz;
    int linhas;
    int colunas;
    NoPowerUp* listaPowerUps; // Cabeça da Lista Encadeada
} MapaJogo;

// --- FUNÇÕES DA LISTA ENCADEADA DE POWER-UPS ---

void AdicionarPowerUp(MapaJogo* mapa, int gridX, int gridY) {
    // 45% de chance de gerar um power-up ao destruir um bloco
    if (GetRandomValue(1, 100) > 45) return;

    NoPowerUp* novo = (NoPowerUp*) malloc(sizeof(NoPowerUp));
    if (novo == NULL) return;

    novo->gridX = gridX;
    novo->gridY = gridY;
    novo->tipo = (TipoPowerUp) GetRandomValue(0, 2);

    // Inserção no início da lista encadeada
    novo->prox = mapa->listaPowerUps;
    mapa->listaPowerUps = novo;
}

void DesenharPowerUps(MapaJogo* mapa) {
    NoPowerUp* atual = mapa->listaPowerUps;
    while (atual != NULL) {
        int px = atual->gridX * TAMANHO_BLOCO;
        int py = atual->gridY * TAMANHO_BLOCO;

        Color corFundo = SKYBLUE;
        const char* sigla = "+B";

        if (atual->tipo == POWERUP_BOMBA_EXTRA) {
            corFundo = DARKBLUE;
            sigla = "+B";
        } else if (atual->tipo == POWERUP_ALCANCE) {
            corFundo = MAROON;
            sigla = "+F";
        } else if (atual->tipo == POWERUP_VELOCIDADE) {
            corFundo = DARKGREEN;
            sigla = "+V";
        }

        DrawRectangleRounded((Rectangle){ px + 4, py + 4, TAMANHO_BLOCO - 8, TAMANHO_BLOCO - 8 }, 0.3f, 4, corFundo);
        DrawRectangleRoundedLines((Rectangle){ px + 4, py + 4, TAMANHO_BLOCO - 8, TAMANHO_BLOCO - 8 }, 0.3f, 4, GOLD);
        DrawText(sigla, px + 10, py + 12, 16, WHITE);

        atual = atual->prox;
    }
}

void LiberarListaPowerUps(NoPowerUp** lista) {
    NoPowerUp* atual = *lista;
    while (atual != NULL) {
        NoPowerUp* temp = atual;
        atual = atual->prox;
        free(temp);
    }
    *lista = NULL;
}

void VerificarColetaPowerUp(MapaJogo* mapa, Jogador* j) {
    Rectangle rectJogador = { j->pos.x, j->pos.y, TAMANHO_JOGADOR, TAMANHO_JOGADOR };
    NoPowerUp* atual = mapa->listaPowerUps;
    NoPowerUp* anterior = NULL;

    while (atual != NULL) {
        Rectangle rectItem = { atual->gridX * TAMANHO_BLOCO + 4, atual->gridY * TAMANHO_BLOCO + 4, TAMANHO_BLOCO - 8, TAMANHO_BLOCO - 8 };

        if (CheckCollisionRecs(rectJogador, rectItem)) {
            if (atual->tipo == POWERUP_BOMBA_EXTRA && j->maxBombas < MAX_BOMBAS) {
                j->maxBombas++;
            } else if (atual->tipo == POWERUP_ALCANCE && j->alcanceBomba < 6) {
                j->alcanceBomba++;
            } else if (atual->tipo == POWERUP_VELOCIDADE && j->velocidade < 5.5f) {
                j->velocidade += 0.6f;
            }

            // Remove o nó da lista encadeada
            NoPowerUp* removido = atual;
            if (anterior == NULL) {
                mapa->listaPowerUps = atual->prox;
                atual = mapa->listaPowerUps;
            } else {
                anterior->prox = atual->prox;
                atual = anterior->prox;
            }
            free(removido);
        } else {
            anterior = atual;
            atual = atual->prox;
        }
    }
}

// --- FUNÇÕES DE MAPA, COLISÃO E EXPLOSÃO ---

bool ChecarColisao(MapaJogo* mapa, float novoX, float novoY) {
    int blocoEsquerda = (int)(novoX) / TAMANHO_BLOCO;
    int blocoDireita  = (int)(novoX + TAMANHO_JOGADOR - 0.01f) / TAMANHO_BLOCO;
    int blocoTopo     = (int)(novoY) / TAMANHO_BLOCO;
    int blocoBase     = (int)(novoY + TAMANHO_JOGADOR - 0.01f) / TAMANHO_BLOCO;

    if (blocoEsquerda < 0 || blocoDireita >= mapa->colunas || blocoTopo < 0 || blocoBase >= mapa->linhas) return true;

    if (mapa->matriz[blocoTopo][blocoEsquerda] != BLOCO_VAZIO) return true;
    if (mapa->matriz[blocoTopo][blocoDireita] != BLOCO_VAZIO) return true;
    if (mapa->matriz[blocoBase][blocoEsquerda] != BLOCO_VAZIO) return true;
    if (mapa->matriz[blocoBase][blocoDireita] != BLOCO_VAZIO) return true;

    return false;
}

void ProcessarExplosao(MapaJogo* mapa, Bomba* b) {
    int cx = (int)(b->pos.x) / TAMANHO_BLOCO;
    int cy = (int)(b->pos.y) / TAMANHO_BLOCO;

    b->expDireita = 0; b->expEsquerda = 0; b->expBaixo = 0; b->expCima = 0;

    for (int r = 1; r <= b->alcance; r++) {
        int nx = cx + r;
        if (nx >= mapa->colunas || mapa->matriz[cy][nx] == BLOCO_PAREDE) break;
        b->expDireita++;
        if (mapa->matriz[cy][nx] == BLOCO_DESTRUTIVEL) break;
    }
    for (int r = 1; r <= b->alcance; r++) {
        int nx = cx - r;
        if (nx < 0 || mapa->matriz[cy][nx] == BLOCO_PAREDE) break;
        b->expEsquerda++;
        if (mapa->matriz[cy][nx] == BLOCO_DESTRUTIVEL) break;
    }
    for (int r = 1; r <= b->alcance; r++) {
        int ny = cy + r;
        if (ny >= mapa->linhas || mapa->matriz[ny][cx] == BLOCO_PAREDE) break;
        b->expBaixo++;
        if (mapa->matriz[ny][cx] == BLOCO_DESTRUTIVEL) break;
    }
    for (int r = 1; r <= b->alcance; r++) {
        int ny = cy - r;
        if (ny < 0 || mapa->matriz[ny][cx] == BLOCO_PAREDE) break;
        b->expCima++;
        if (mapa->matriz[ny][cx] == BLOCO_DESTRUTIVEL) break;
    }
}

void LimparBlocosDestruidos(MapaJogo* mapa, Bomba* b) {
    int cx = (int)(b->pos.x) / TAMANHO_BLOCO;
    int cy = (int)(b->pos.y) / TAMANHO_BLOCO;

    if (b->expDireita > 0 && mapa->matriz[cy][cx + b->expDireita] == BLOCO_DESTRUTIVEL) {
        mapa->matriz[cy][cx + b->expDireita] = BLOCO_VAZIO;
        AdicionarPowerUp(mapa, cx + b->expDireita, cy);
    }
    if (b->expEsquerda > 0 && mapa->matriz[cy][cx - b->expEsquerda] == BLOCO_DESTRUTIVEL) {
        mapa->matriz[cy][cx - b->expEsquerda] = BLOCO_VAZIO;
        AdicionarPowerUp(mapa, cx - b->expEsquerda, cy);
    }
    if (b->expBaixo > 0 && mapa->matriz[cy + b->expBaixo][cx] == BLOCO_DESTRUTIVEL) {
        mapa->matriz[cy + b->expBaixo][cx] = BLOCO_VAZIO;
        AdicionarPowerUp(mapa, cx, cy + b->expBaixo);
    }
    if (b->expCima > 0 && mapa->matriz[cy - b->expCima][cx] == BLOCO_DESTRUTIVEL) {
        mapa->matriz[cy - b->expCima][cx] = BLOCO_VAZIO;
        AdicionarPowerUp(mapa, cx, cy - b->expCima);
    }
}

bool ChecarImpactoJogador(Jogador* j, int gridX, int gridY) {
    Rectangle rectJogador = { j->pos.x, j->pos.y, TAMANHO_JOGADOR, TAMANHO_JOGADOR };
    Rectangle rectExplosao = { gridX * TAMANHO_BLOCO, gridY * TAMANHO_BLOCO, TAMANHO_BLOCO, TAMANHO_BLOCO };
    return CheckCollisionRecs(rectJogador, rectExplosao);
}

void AplicarDanoBomba(Jogador* alvo, Bomba* b) {
    if (!alvo->vivo) return;
    int bx = b->pos.x / TAMANHO_BLOCO;
    int by = b->pos.y / TAMANHO_BLOCO;

    if (ChecarImpactoJogador(alvo, bx, by)) alvo->vivo = false;
    for (int r = 1; r <= b->expDireita; r++) if (ChecarImpactoJogador(alvo, bx + r, by)) alvo->vivo = false;
    for (int r = 1; r <= b->expEsquerda; r++) if (ChecarImpactoJogador(alvo, bx - r, by)) alvo->vivo = false;
    for (int r = 1; r <= b->expBaixo; r++) if (ChecarImpactoJogador(alvo, bx, by + r)) alvo->vivo = false;
    for (int r = 1; r <= b->expCima; r++) if (ChecarImpactoJogador(alvo, bx, by - r)) alvo->vivo = false;
}

// --- FUNÇÕES DE DESENHO DO JOGO ---

void DesenharBlocoExplosao(int gridX, int gridY) {
    DrawRectangle(gridX * TAMANHO_BLOCO, gridY * TAMANHO_BLOCO, TAMANHO_BLOCO, TAMANHO_BLOCO, ORANGE);
    DrawRectangle(gridX * TAMANHO_BLOCO + 5, gridY * TAMANHO_BLOCO + 5, TAMANHO_BLOCO - 10, TAMANHO_BLOCO - 10, YELLOW);
}

void DesenharBombaAnimada(Bomba* b, Texture2D textura) {
    if (textura.id == 0) {
        DrawCircle(b->pos.x + TAMANHO_BLOCO / 2, b->pos.y + TAMANHO_BLOCO / 2, TAMANHO_BLOCO / 3, BLACK);
        return;
    }

    float larguraFrame = (float)textura.width / FRAMES_BOMBA;
    float alturaFrame = (float)textura.height;

    Rectangle sourceRec = { b->frameAtual * larguraFrame, 0.0f, larguraFrame, alturaFrame };
    Rectangle destRec = { b->pos.x, b->pos.y, (float)TAMANHO_BLOCO, (float)TAMANHO_BLOCO };
    DrawTexturePro(textura, sourceRec, destRec, (Vector2){ 0.0f, 0.0f }, 0.0f, WHITE);
}

void DesenharJogador(Jogador* j, Texture2D texBaixo, Texture2D texCima, Texture2D texEsquerda, Texture2D texDireita) {
    Texture2D texturaAtual = texBaixo;

    switch (j->direcaoAtual) {
        case DIRECAO_BAIXO:    texturaAtual = texBaixo; break;
        case DIRECAO_CIMA:     texturaAtual = texCima; break;
        case DIRECAO_ESQUERDA: texturaAtual = texEsquerda; break;
        case DIRECAO_DIREITA:  texturaAtual = texDireita; break;
    }

    if (texturaAtual.id == 0) {
        Color cor = (j->keyBomb == KEY_SPACE) ? BLUE : RED;
        DrawRectangle(j->pos.x, j->pos.y, TAMANHO_JOGADOR, TAMANHO_JOGADOR, cor);
        return;
    }

    float larguraFrame = (float)texturaAtual.width / FRAMES_JOGADOR;
    float alturaFrame = (float)texturaAtual.height;

    Rectangle sourceRec = { j->frameAtual * larguraFrame, 0.0f, larguraFrame, alturaFrame };
    Rectangle destRec = { j->pos.x, j->pos.y, (float)TAMANHO_JOGADOR, (float)TAMANHO_JOGADOR };
    DrawTexturePro(texturaAtual, sourceRec, destRec, (Vector2){ 0.0f, 0.0f }, 0.0f, WHITE);
}

void DesenharMapa(MapaJogo* mapa, Texture2D texParede, Texture2D texDestrutivel) {
    for (int r = 0; r < mapa->linhas; r++) {
        for (int c = 0; c < mapa->colunas; c++) {
            float x = c * TAMANHO_BLOCO;
            float y = r * TAMANHO_BLOCO;

            if (mapa->matriz[r][c] == BLOCO_PAREDE) {
                if (texParede.id != 0) {
                    Rectangle src = { 0, 0, (float)texParede.width, (float)texParede.height };
                    Rectangle dst = { x, y, TAMANHO_BLOCO, TAMANHO_BLOCO };
                    DrawTexturePro(texParede, src, dst, (Vector2){ 0, 0 }, 0.0f, WHITE);
                } else {
                    DrawRectangle(x, y, TAMANHO_BLOCO - 2, TAMANHO_BLOCO - 2, DARKGRAY);
                }
            } else if (mapa->matriz[r][c] == BLOCO_DESTRUTIVEL) {
                if (texDestrutivel.id != 0) {
                    Rectangle src = { 0, 0, (float)texDestrutivel.width, (float)texDestrutivel.height };
                    Rectangle dst = { x, y, TAMANHO_BLOCO, TAMANHO_BLOCO };
                    DrawTexturePro(texDestrutivel, src, dst, (Vector2){ 0, 0 }, 0.0f, WHITE);
                } else {
                    DrawRectangle(x, y, TAMANHO_BLOCO - 2, TAMANHO_BLOCO - 2, DARKBROWN);
                }
            } else {
                DrawRectangle(x, y, TAMANHO_BLOCO - 2, TAMANHO_BLOCO - 2, LIGHTGRAY);
            }
        }
    }
    DesenharPowerUps(mapa);
}

// --- INICIALIZAÇÃO E LIMPEZA ---

MapaJogo* CriarMapa(int linhas, int colunas) {
    MapaJogo* mapa = (MapaJogo*) malloc(sizeof(MapaJogo));
    mapa->linhas = linhas;
    mapa->colunas = colunas;
    mapa->listaPowerUps = NULL;

    mapa->matriz = (TipoBloco**) malloc(linhas * sizeof(TipoBloco*));
    for (int i = 0; i < linhas; i++) {
        mapa->matriz[i] = (TipoBloco*) malloc(colunas * sizeof(TipoBloco));
    }

    for (int r = 0; r < linhas; r++) {
        for (int c = 0; c < colunas; c++) {
            if (r == 0 || r == linhas - 1 || c == 0 || c == colunas - 1 || (r % 2 == 0 && c % 2 == 0)) {
                mapa->matriz[r][c] = BLOCO_PAREDE;
            } else if ((r > 2 || c > 2) && (GetRandomValue(0, 10) > 4)) {
                mapa->matriz[r][c] = BLOCO_DESTRUTIVEL;
            } else {
                mapa->matriz[r][c] = BLOCO_VAZIO;
            }
        }
    }

    mapa->matriz[1][1] = BLOCO_VAZIO;
    mapa->matriz[1][2] = BLOCO_VAZIO;
    mapa->matriz[2][1] = BLOCO_VAZIO;

    mapa->matriz[linhas - 2][colunas - 2] = BLOCO_VAZIO;
    mapa->matriz[linhas - 2][colunas - 3] = BLOCO_VAZIO;
    mapa->matriz[linhas - 3][colunas - 2] = BLOCO_VAZIO;

    return mapa;
}

Jogador* CriarJogador(const char* nomeEntrada, float startX, float startY, KeyboardKey up, KeyboardKey down, KeyboardKey left, KeyboardKey right, KeyboardKey bomb) {
    Jogador* j = (Jogador*) malloc(sizeof(Jogador));
    j->pos.x = startX;
    j->pos.y = startY;
    j->velocidade = 3.0f;
    j->maxBombas = 1;
    j->alcanceBomba = 2;
    j->vivo = true;
    j->frameAtual = 0;
    j->tempoFrame = 0.0f;
    j->movendo = false;
    j->direcaoAtual = DIRECAO_BAIXO;

    j->keyUp = up;
    j->keyDown = down;
    j->keyLeft = left;
    j->keyRight = right;
    j->keyBomb = bomb;

    if (strcmp(nomeEntrada, "") == 0) strcpy(j->nome, "Jogador");
    else strcpy(j->nome, nomeEntrada);

    for (int i = 0; i < MAX_BOMBAS; i++) {
        j->bombas[i].ativa = false;
        j->bombas[i].explodindo = false;
        j->bombas[i].alcance = j->alcanceBomba;
        j->bombas[i].frameAtual = 0;
        j->bombas[i].tempoFrame = 0.0f;
    }
    return j;
}

void PlantarBomba(Jogador* j) {
    for (int i = 0; i < j->maxBombas; i++) {
        if (!j->bombas[i].ativa) {
            int gridX = (int)(j->pos.x + TAMANHO_JOGADOR / 2) / TAMANHO_BLOCO;
            int gridY = (int)(j->pos.y + TAMANHO_JOGADOR / 2) / TAMANHO_BLOCO;

            j->bombas[i].pos.x = gridX * TAMANHO_BLOCO;
            j->bombas[i].pos.y = gridY * TAMANHO_BLOCO;
            j->bombas[i].temporizador = 2.0f;
            j->bombas[i].alcance = j->alcanceBomba;
            j->bombas[i].ativa = true;
            j->bombas[i].explodindo = false;
            j->bombas[i].frameAtual = 0;
            j->bombas[i].tempoFrame = 0.0f;
            break;
        }
    }
}

void LiberarMapa(MapaJogo* mapa) {
    if (!mapa) return;
    LiberarListaPowerUps(&mapa->listaPowerUps);
    for (int i = 0; i < mapa->linhas; i++) free(mapa->matriz[i]);
    free(mapa->matriz);
    free(mapa);
}

void ResetarPartida(MapaJogo** mapa, Jogador** jogadores, bool* emEspera, float* tempoEspera) {
    if (*mapa != NULL) LiberarMapa(*mapa);
    if (jogadores[0] != NULL) free(jogadores[0]);
    if (jogadores[1] != NULL) free(jogadores[1]);

    *mapa = CriarMapa(LINHAS_MAPA, COLUNAS_MAPA);
    jogadores[0] = CriarJogador("Jogador 1", TAMANHO_BLOCO + 5, TAMANHO_BLOCO + 5, KEY_W, KEY_S, KEY_A, KEY_D, KEY_SPACE);
    jogadores[1] = CriarJogador("Jogador 2", (COLUNAS_MAPA - 2) * TAMANHO_BLOCO + 5, (LINHAS_MAPA - 2) * TAMANHO_BLOCO + 5, KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_ENTER);

    *emEspera = true;
    *tempoEspera = 3.0f;
}

// --- FUNÇÕES DE MENU E INTERFACE ---

bool DesenharBotao(Rectangle bounds, const char* texto, Color corNormal, Color corHover) {
    Vector2 mouse = GetMousePosition();
    bool hover = CheckCollisionPointRec(mouse, bounds);
    bool clicado = hover && IsMouseButtonPressed(MOUSE_LEFT_BUTTON);

    DrawRectangleRounded(bounds, 0.25f, 6, hover ? corHover : corNormal);
    DrawRectangleRoundedLines(bounds, 0.25f, 6, WHITE);

    int larguraTexto = MeasureText(texto, 20);
    DrawText(texto, bounds.x + (bounds.width - larguraTexto) / 2, bounds.y + (bounds.height - 20) / 2, 20, WHITE);

    return clicado;
}

void DesenharMenuInicial(int larguraTela, int alturaTela, EstadoJogo* estado, bool* musicaAtiva, bool* precisaReiniciar, bool* sairJogo) {
    ClearBackground((Color){ 25, 28, 36, 255 });

    const char* titulo = "DETONATRIX";
    int largTitulo = MeasureText(titulo, 52);
    DrawText(titulo, (larguraTela - largTitulo) / 2, 70, 52, ORANGE);

    const char* sub = "2 JOGADORES - POWER-UPS";
    int largSub = MeasureText(sub, 18);
    DrawText(sub, (larguraTela - largSub) / 2, 130, 18, LIGHTGRAY);

    float btnW = 260;
    float btnH = 48;
    float btnX = (larguraTela - btnW) / 2;

    if (DesenharBotao((Rectangle){ btnX, 195, btnW, btnH }, "INICIAR JOGO", DARKGREEN, GREEN)) {
        *precisaReiniciar = true;
        *estado = ESTADO_JOGANDO;
    }

    const char* textoMusica = *musicaAtiva ? "MUSICA: LIGADA" : "MUSICA: DESLIGADA";
    if (DesenharBotao((Rectangle){ btnX, 260, btnW, btnH }, textoMusica, DARKBLUE, BLUE)) {
        *musicaAtiva = !(*musicaAtiva);
    }

    if (DesenharBotao((Rectangle){ btnX, 325, btnW, btnH }, "SAIR", MAROON, RED)) {
        *sairJogo = true;
    }

    DrawText("J1: WASD + Espaco  |  J2: Setas + Enter  |  Pausa: Q ou ESC", 45, alturaTela - 75, 16, GRAY);
    DrawText("Power-ups:  [+B] +1 Bomba   [+F] +1 Alcance   [+V] +Velocidade", 45, alturaTela - 45, 16, GOLD);
}

void DesenharMenuPausa(int larguraTela, int alturaTela, EstadoJogo* estado, bool* musicaAtiva, bool* precisaReiniciar) {
    DrawRectangle(0, 0, larguraTela, alturaTela, Fade(BLACK, 0.72f));

    const char* titulo = "JOGO PAUSADO";
    int largTitulo = MeasureText(titulo, 38);
    DrawText(titulo, (larguraTela - largTitulo) / 2, 95, 38, WHITE);

    float btnW = 260;
    float btnH = 46;
    float btnX = (larguraTela - btnW) / 2;

    if (DesenharBotao((Rectangle){ btnX, 165, btnW, btnH }, "CONTINUAR", DARKGREEN, GREEN)) {
        *estado = ESTADO_JOGANDO;
    }

    const char* textoMusica = *musicaAtiva ? "MUSICA: LIGADA" : "MUSICA: DESLIGADA";
    if (DesenharBotao((Rectangle){ btnX, 225, btnW, btnH }, textoMusica, DARKBLUE, BLUE)) {
        *musicaAtiva = !(*musicaAtiva);
    }

    if (DesenharBotao((Rectangle){ btnX, 285, btnW, btnH }, "REINICIAR PARTIDA", ORANGE, GOLD)) {
        *precisaReiniciar = true;
        *estado = ESTADO_JOGANDO;
    }

    if (DesenharBotao((Rectangle){ btnX, 345, btnW, btnH }, "VOLTAR AO MENU", MAROON, RED)) {
        *estado = ESTADO_MENU;
    }
}

void DesenharTelaFimDeJogo(int larguraTela, int alturaTela, Jogador* j1, Jogador* j2, EstadoJogo* estado, bool* precisaReiniciar) {
    DrawRectangle(0, 0, larguraTela, alturaTela, Fade(BLACK, 0.72f));

    const char* msg = "EMPATE! AMBOS MORRERAM";
    Color corMsg = YELLOW;

    if (j1->vivo && !j2->vivo) {
        msg = "JOGADOR 1 VENCEU!";
        corMsg = SKYBLUE;
    } else if (!j1->vivo && j2->vivo) {
        msg = "JOGADOR 2 VENCEU!";
        corMsg = RED;
    }

    int largMsg = MeasureText(msg, 34);
    DrawText(msg, (larguraTela - largMsg) / 2, 140, 34, corMsg);

    float btnW = 260;
    float btnH = 48;
    float btnX = (larguraTela - btnW) / 2;

    if (DesenharBotao((Rectangle){ btnX, 220, btnW, btnH }, "JOGAR NOVAMENTE", DARKGREEN, GREEN)) {
        *precisaReiniciar = true;
        *estado = ESTADO_JOGANDO;
    }

    if (DesenharBotao((Rectangle){ btnX, 285, btnW, btnH }, "MENU PRINCIPAL", DARKBLUE, BLUE)) {
        *estado = ESTADO_MENU;
    }
}

// --- LOOP PRINCIPAL ---

int main(void) {
    const int larguraTela = COLUNAS_MAPA * TAMANHO_BLOCO;
    const int alturaTela = LINHAS_MAPA * TAMANHO_BLOCO + 40;

    InitWindow(larguraTela, alturaTela, "Detonatrix - 2 Jogadores");
    SetExitKey(KEY_NULL); // Impede que ESC feche a janela direto, abrindo o menu de pausa
    InitAudioDevice();
    SetTargetFPS(60);

    Texture2D texturaBomba = LoadTexture(CAMINHO_SPRITE_BOMBA);
    Texture2D texJogadorBaixo = LoadTexture(CAMINHO_SPRITE_JOGADOR_BAIXO);
    Texture2D texJogadorCima = LoadTexture(CAMINHO_SPRITE_JOGADOR_CIMA);
    Texture2D texJogadorEsquerda = LoadTexture(CAMINHO_SPRITE_JOGADOR_ESQUERDA);
    Texture2D texJogadorDireita = LoadTexture(CAMINHO_SPRITE_JOGADOR_DIREITA);

    Texture2D texParede = LoadTexture(CAMINHO_SPRITE_PAREDE);
    Texture2D texDestrutivel = LoadTexture(CAMINHO_SPRITE_DESTRUTIVEL);

    Sound somExplosao = LoadSound(CAMINHO_SOM_EXPLOSAO);
    Sound somDerrota = LoadSound(CAMINHO_SOM_DERROTA);
    Music somMusica = LoadMusicStream(CAMINHO_SOM_DE_FUNDO);

    EstadoJogo estado = ESTADO_MENU;
    MapaJogo* mapa = NULL;
    Jogador* jogadores[2] = { NULL, NULL };

    bool emEspera = false;
    float tempoEspera = 3.0f;
    bool musicaAtiva = true;
    bool precisaReiniciar = false;
    bool sairJogo = false;

    ResetarPartida(&mapa, jogadores, &emEspera, &tempoEspera);
    PlayMusicStream(somMusica);

    while (!WindowShouldClose() && !sairJogo) {
        float deltaTime = GetFrameTime();

        if (musicaAtiva) {
            if (!IsMusicStreamPlaying(somMusica)) ResumeMusicStream(somMusica);
            UpdateMusicStream(somMusica);
        } else {
            if (IsMusicStreamPlaying(somMusica)) PauseMusicStream(somMusica);
        }

        if (precisaReiniciar) {
            ResetarPartida(&mapa, jogadores, &emEspera, &tempoEspera);
            precisaReiniciar = false;
        }

        if (estado == ESTADO_JOGANDO) {
            if (emEspera) {
                tempoEspera -= deltaTime;
                if (tempoEspera <= 0.0f) {
                    emEspera = false;
                }
            }

            if ((IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_ESCAPE)) && !emEspera) {
                estado = ESTADO_PAUSADO;
            }

            if (!emEspera) {
                for (int k = 0; k < 2; k++) {
                    Jogador* j = jogadores[k];
                    if (!j->vivo) continue;

                    float proximoX = j->pos.x;
                    float proximoY = j->pos.y;
                    j->movendo = false;

                    if (IsKeyDown(j->keyRight)) { proximoX += j->velocidade; j->direcaoAtual = DIRECAO_DIREITA; j->movendo = true; }
                    else if (IsKeyDown(j->keyLeft)) { proximoX -= j->velocidade; j->direcaoAtual = DIRECAO_ESQUERDA; j->movendo = true; }
                    if (!ChecarColisao(mapa, proximoX, j->pos.y)) j->pos.x = proximoX;

                    if (IsKeyDown(j->keyUp)) { proximoY -= j->velocidade; j->direcaoAtual = DIRECAO_CIMA; j->movendo = true; }
                    else if (IsKeyDown(j->keyDown)) { proximoY += j->velocidade; j->direcaoAtual = DIRECAO_BAIXO; j->movendo = true; }
                    if (!ChecarColisao(mapa, j->pos.x, proximoY)) j->pos.y = proximoY;

                    VerificarColetaPowerUp(mapa, j);

                    if (j->movendo) {
                        j->tempoFrame += deltaTime;
                        if (j->tempoFrame >= 0.12f) {
                            j->tempoFrame = 0.0f;
                            j->frameAtual = (j->frameAtual + 1) % FRAMES_JOGADOR;
                        }
                    } else {
                        j->frameAtual = 0;
                    }

                    if (IsKeyPressed(j->keyBomb)) {
                        PlantarBomba(j);
                    }

                    for (int i = 0; i < j->maxBombas; i++) {
                        if (j->bombas[i].ativa) {
                            if (!j->bombas[i].explodindo) {
                                j->bombas[i].temporizador -= deltaTime;
                                j->bombas[i].tempoFrame += deltaTime;

                                if (j->bombas[i].tempoFrame >= 0.15f) {
                                    j->bombas[i].tempoFrame = 0.0f;
                                    j->bombas[i].frameAtual = (j->bombas[i].frameAtual + 1) % FRAMES_BOMBA;
                                }

                                if (j->bombas[i].temporizador <= 0) {
                                    j->bombas[i].explodindo = true;
                                    j->bombas[i].tempoExplosao = 0.4f;
                                    ProcessarExplosao(mapa, &j->bombas[i]);
                                    PlaySound(somExplosao);
                                }
                            } else {
                                j->bombas[i].tempoExplosao -= deltaTime;

                                AplicarDanoBomba(jogadores[0], &j->bombas[i]);
                                AplicarDanoBomba(jogadores[1], &j->bombas[i]);

                                if (j->bombas[i].tempoExplosao <= 0) {
                                    LimparBlocosDestruidos(mapa, &j->bombas[i]);
                                    j->bombas[i].ativa = false;
                                    j->bombas[i].explodindo = false;
                                }
                            }
                        }
                    }
                }

                if (!jogadores[0]->vivo || !jogadores[1]->vivo) {
                    estado = ESTADO_FIM_DE_JOGO;
                    PlaySound(somDerrota);
                }
            }
        } else if (estado == ESTADO_PAUSADO) {
            if (IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_ESCAPE)) {
                estado = ESTADO_JOGANDO;
            }
        }

        BeginDrawing();
        ClearBackground(RAYWHITE);

        if (estado == ESTADO_MENU) {
            DesenharMenuInicial(larguraTela, alturaTela, &estado, &musicaAtiva, &precisaReiniciar, &sairJogo);
        } else {
            DesenharMapa(mapa, texParede, texDestrutivel);

            for (int k = 0; k < 2; k++) {
                for (int i = 0; i < jogadores[k]->maxBombas; i++) {
                    if (jogadores[k]->bombas[i].ativa) {
                        if (!jogadores[k]->bombas[i].explodindo) {
                            DesenharBombaAnimada(&jogadores[k]->bombas[i], texturaBomba);
                        } else {
                            int bx = jogadores[k]->bombas[i].pos.x / TAMANHO_BLOCO;
                            int by = jogadores[k]->bombas[i].pos.y / TAMANHO_BLOCO;

                            DesenharBlocoExplosao(bx, by);
                            for (int r = 1; r <= jogadores[k]->bombas[i].expDireita; r++) DesenharBlocoExplosao(bx + r, by);
                            for (int r = 1; r <= jogadores[k]->bombas[i].expEsquerda; r++) DesenharBlocoExplosao(bx - r, by);
                            for (int r = 1; r <= jogadores[k]->bombas[i].expBaixo; r++)    DesenharBlocoExplosao(bx, by + r);
                            for (int r = 1; r <= jogadores[k]->bombas[i].expCima; r++)      DesenharBlocoExplosao(bx, by - r);
                        }
                    }
                }
            }

            for (int k = 0; k < 2; k++) {
                if (jogadores[k]->vivo) {
                    if (k == 0) {
                        DesenharJogador(jogadores[k], texJogadorBaixo, texJogadorCima, texJogadorEsquerda, texJogadorDireita);
                    } else {
                        Texture2D texVazia = { 0 };
                        DesenharJogador(jogadores[k], texVazia, texVazia, texVazia, texVazia);
                    }
                }
            }

            DrawRectangle(0, LINHAS_MAPA * TAMANHO_BLOCO, larguraTela, 40, BLACK);
            DrawText(TextFormat("J1: B:%d F:%d", jogadores[0]->maxBombas, jogadores[0]->alcanceBomba), 10, LINHAS_MAPA * TAMANHO_BLOCO + 12, 16, SKYBLUE);
            DrawText(TextFormat("J2: B:%d F:%d", jogadores[1]->maxBombas, jogadores[1]->alcanceBomba), 140, LINHAS_MAPA * TAMANHO_BLOCO + 12, 16, RED);
            DrawText("[Q/ESC] Pausar", larguraTela - 145, LINHAS_MAPA * TAMANHO_BLOCO + 12, 16, WHITE);

            if (emEspera && estado == ESTADO_JOGANDO) {
                int segundos = (int)tempoEspera + 1;
                DrawText(TextFormat("%d", segundos), larguraTela / 2 - 15, alturaTela / 2 - 50, 70, YELLOW);
            }

            if (estado == ESTADO_PAUSADO) {
                DesenharMenuPausa(larguraTela, alturaTela, &estado, &musicaAtiva, &precisaReiniciar);
            } else if (estado == ESTADO_FIM_DE_JOGO) {
                DesenharTelaFimDeJogo(larguraTela, alturaTela, jogadores[0], jogadores[1], &estado, &precisaReiniciar);
            }
        }

        EndDrawing();
    }

    UnloadTexture(texturaBomba);
    UnloadTexture(texJogadorBaixo);
    UnloadTexture(texJogadorCima);
    UnloadTexture(texJogadorEsquerda);
    UnloadTexture(texJogadorDireita);
    UnloadTexture(texParede);
    UnloadTexture(texDestrutivel);

    UnloadSound(somExplosao);
    UnloadSound(somDerrota);
    UnloadMusicStream(somMusica);
    CloseAudioDevice();

    if (jogadores[0]) free(jogadores[0]);
    if (jogadores[1]) free(jogadores[1]);
    LiberarMapa(mapa);
    CloseWindow();

    return 0;
}