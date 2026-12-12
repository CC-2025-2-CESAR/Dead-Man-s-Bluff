#ifndef RESULTADO_TEXTO_H
#define RESULTADO_TEXTO_H

#include <stdbool.h>
#include <stddef.h>

#include "poker.h"

/**
 * Textos que explicam o resultado de uma mão, em português. Só leem as
 * avaliações do motor de pôquer: não decidem quem venceu.
 */

/** Maior tamanho de texto que as funções abaixo escrevem, com o terminador. */
#define RESULTADO_TEXTO_MAXIMO 160

/**
 * Nome de uma combinação com o que a distingue: "Par de Reis", "Dois pares:
 * Ases e Damas", "Sequência até o Nove", "Full house: Reis e Damas".
 *
 * @param valor avaliação da mão.
 * @param saida recebe o texto.
 * @param tamanho capacidade de saida.
 */
void resultado_nome_da_combinacao(const PokerHandValue *valor, char *saida, size_t tamanho);

/**
 * Explica por que uma mão venceu a outra no showdown: a categoria mais
 * forte ou, na mesma categoria, a primeira carta que desempata, apontando o
 * kicker quando é ele quem decide. Numa mão igual, diz que o pote é dividido.
 *
 * @param vencedora avaliação da mão que venceu (ou uma das duas, num empate).
 * @param perdedora avaliação da outra mão.
 * @param saida recebe o texto.
 * @param tamanho capacidade de saida.
 */
void resultado_motivo_da_vitoria(const PokerHandValue *vencedora,
                                 const PokerHandValue *perdedora,
                                 char *saida,
                                 size_t tamanho);

/**
 * Diz se uma carta faz parte das cinco cartas de uma avaliação.
 *
 * @return true se a carta aparece em valor->best.
 */
bool resultado_carta_na_combinacao(const PokerHandValue *valor, PokerCard carta);

#endif
