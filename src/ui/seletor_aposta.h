#ifndef SELETOR_APOSTA_H
#define SELETOR_APOSTA_H

#include <stdbool.h>

#include "core/partida.h"
#include "gameplay/faixa_aposta.h"
#include "poker.h"
#include "raylib.h"

/*
 * O seletor do valor da aposta, na tira acima dos botões da vez: atalhos de
 * fração do pote, os botões de menos e de mais, uma barra que se arrasta e o
 * valor escolhido. Aqui ficam só o lugar de cada peça e o desenho; as contas
 * estão em gameplay/faixa_aposta.h, e quem registra os cliques e lê o mouse
 * é a interface.
 */

/** Quantos atalhos de fração do pote o seletor tem (1/2, 3/4 e pote). */
#define SELETOR_FRACOES 3

/** Onde cada peça do seletor fica, na tela lógica. */
typedef struct {
    Rectangle area;
    Rectangle fracoes[SELETOR_FRACOES];
    Rectangle menos;
    Rectangle trilho;
    Rectangle mais;
    Rectangle valor;
} SeletorAposta;

/**
 * Lê os limites da aposta do jogador na partida.
 *
 * @return true se ele pode apostar ou aumentar agora; false senão.
 */
bool seletor_aposta_faixa(const Partida *partida, FaixaDeAposta *faixa);

/**
 * Posiciona as peças do seletor numa tira de altura fixa.
 *
 * @param direita borda direita da tira.
 * @param y topo da tira.
 */
SeletorAposta seletor_aposta_posicionar(float direita, float y);

/** O total que corresponde a uma posição x da tela sobre a barra. */
PokerChips seletor_aposta_no_trilho(const SeletorAposta *seletor, const FaixaDeAposta *faixa, float x);

/** Desenha a barra com a marca de cada atalho e o cursor no valor escolhido. */
void seletor_aposta_desenhar_trilho(const SeletorAposta *seletor,
                                    const FaixaDeAposta *faixa,
                                    PokerChips escolhida,
                                    bool arrastando);

#endif
