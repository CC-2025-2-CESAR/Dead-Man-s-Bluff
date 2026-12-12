#ifndef FAIXA_APOSTA_H
#define FAIXA_APOSTA_H

#include <stdbool.h>

#include "poker.h"

/*
 * As contas do seletor de aposta: quais totais o jogador pode escolher e como
 * um atalho de fração do pote vira um total. Não mexe na mesa de pôquer: só
 * lê o que ela diz que é legal e fica dentro disso.
 */

/**
 * O que limita a aposta que o jogador pode escolher agora.
 *
 * minimo e maximo: o menor e o maior total que ele pode colocar na rodada.
 * pote: o pote da mesa, já com as apostas da rodada.
 * aposta_atual: o total que se paga para continuar (a maior aposta da rodada).
 * a_pagar: quanto falta o jogador pagar para igualar.
 * passo: de quanto em quanto os atalhos e a barra arredondam o valor, que é
 * o small blind: valores redondos, sem prender o jogador a uma ficha por vez.
 */
typedef struct {
    PokerChips minimo;
    PokerChips maximo;
    PokerChips pote;
    PokerChips aposta_atual;
    PokerChips a_pagar;
    PokerChips passo;
} FaixaDeAposta;

/**
 * Monta a faixa a partir das ações legais do jogador e da mesa.
 *
 * @return true se ele pode apostar ou aumentar agora, com um intervalo
 * válido; false senão (e a faixa fica intacta).
 */
bool faixa_aposta_montar(FaixaDeAposta *faixa, const PokerLegalActions *legais, const PokerTable *mesa);

/**
 * O total que corresponde a uma fração do pote: a aposta atual mais a fração
 * do pote depois de pagar o que falta, que é como se conta "meio pote" ou
 * "pote" no Texas Hold'em. Sem aposta a pagar, é a fração do pote. O resultado
 * é arredondado ao passo e mantido entre o mínimo e o máximo legais.
 *
 * @param numerador e denominador a fração (1/2, 3/4, 1/1).
 */
PokerChips faixa_aposta_fracao_do_pote(const FaixaDeAposta *faixa, int numerador, int denominador);

/**
 * O total que corresponde a um ponto da barra, de 0 (mínimo) a 1 (máximo),
 * arredondado ao passo. As pontas valem o mínimo e o máximo exatos.
 */
PokerChips faixa_aposta_no_ponto(const FaixaDeAposta *faixa, float ponto);

/** Onde, de 0 a 1, um total cai entre o mínimo e o máximo. */
float faixa_aposta_posicao(const FaixaDeAposta *faixa, PokerChips total);

#endif
