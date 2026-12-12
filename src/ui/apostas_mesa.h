#ifndef APOSTAS_MESA_H
#define APOSTAS_MESA_H

#include "core/eventos.h"
#include "core/partida.h"
#include "raylib.h"

/*
 * As apostas da rodada na frente de cada jogador, os blinds e a vez de quem
 * joga. É só apresentação: a mesa de pôquer, o pote e a IA continuam como
 * estão. As fichas ficam na frente de quem apostou até a rodada acabar; aí
 * seguem para o pote do centro (ou, ao fim da mão, para o vencedor).
 */

/**
 * Anota o que um evento da mão muda nas fichas da frente. Chamar com todos
 * os eventos, na ordem, antes de desenhar o quadro.
 */
void apostas_mesa_registrar_evento(const EventoJogo *evento);

/**
 * Quantas fichas aparecem na frente dos jogadores agora, incluindo as que
 * ainda estão a caminho do centro. O pote do centro mostra o pote da mesa
 * menos isto.
 */
PokerChips apostas_mesa_na_frente(void);

/**
 * Pote que o centro deve mostrar: o pote da mesa sem as fichas que ainda
 * estão na frente dos jogadores. Enquanto as fichas de uma mão paga seguem
 * para o vencedor, o pote antes do pagamento.
 */
PokerChips apostas_mesa_pote_do_centro(const Partida *partida);

/**
 * Desenha as fichas apostadas, o valor delas, o dealer e os blinds de cada
 * jogador, e o destaque de quem tem a vez. Chamar depois dos contadores e
 * antes das cartas.
 *
 * @param partida partida em andamento.
 * @param contador_jogador área do contador de fichas do jogador, que recebe o destaque da vez.
 * @param contador_adversario área do contador de fichas do adversário.
 * @param pote_do_centro área do contador do pote, para onde as fichas vão.
 */
void apostas_mesa_desenhar(const Partida *partida,
                           Rectangle contador_jogador,
                           Rectangle contador_adversario,
                           Rectangle pote_do_centro);

#endif
