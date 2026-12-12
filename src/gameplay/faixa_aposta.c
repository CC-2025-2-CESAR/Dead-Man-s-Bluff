#include "gameplay/faixa_aposta.h"

#include <math.h>

/* As pontas da barra: perto delas vale o extremo exato, que é onde ficam o mínimo e o all-in. */
#define PONTA_DA_BARRA 0.015f

static PokerChips limitar(const FaixaDeAposta *faixa, PokerChips total)
{
    if (total > faixa->maximo)
        total = faixa->maximo;

    return total < faixa->minimo ? faixa->minimo : total;
}

/** Arredonda ao múltiplo mais próximo do passo, sem sair dos limites. */
static PokerChips arredondar(const FaixaDeAposta *faixa, PokerChips total)
{
    PokerChips passo = faixa->passo > 0 ? faixa->passo : 1;

    total = ((total + passo / 2) / passo) * passo;
    return limitar(faixa, total);
}

bool faixa_aposta_montar(FaixaDeAposta *faixa, const PokerLegalActions *legais, const PokerTable *mesa)
{
    FaixaDeAposta montada;

    if (faixa == NULL || legais == NULL || mesa == NULL || (!legais->bet && !legais->raise) ||
        legais->max_total < legais->min_total)
        return false;

    montada.minimo = legais->min_total;
    montada.maximo = legais->max_total;
    montada.pote = poker_pot(mesa);
    montada.aposta_atual = mesa->current_bet;
    montada.a_pagar = legais->call_cost;
    montada.passo = mesa->big_blind / 2 > 0 ? mesa->big_blind / 2 : 1;
    *faixa = montada;
    return true;
}

PokerChips faixa_aposta_fracao_do_pote(const FaixaDeAposta *faixa, int numerador, int denominador)
{
    PokerChips depois_de_pagar;
    PokerChips parte;

    if (faixa == NULL)
        return 0;

    if (denominador <= 0 || numerador < 0)
        return faixa->minimo;

    depois_de_pagar = faixa->pote + faixa->a_pagar;

    if (numerador > 0 && depois_de_pagar > POKER_MAX_STACK / (PokerChips)numerador)
        return faixa->maximo;

    parte = ((PokerChips)numerador * depois_de_pagar + (PokerChips)denominador / 2) / (PokerChips)denominador;
    return arredondar(faixa, faixa->aposta_atual + parte);
}

PokerChips faixa_aposta_no_ponto(const FaixaDeAposta *faixa, float ponto)
{
    PokerChips total;

    if (faixa == NULL)
        return 0;

    if (!(ponto > PONTA_DA_BARRA))
        return faixa->minimo;

    if (ponto >= 1.0f - PONTA_DA_BARRA)
        return faixa->maximo;

    total = faixa->minimo + (PokerChips)llround((double)(faixa->maximo - faixa->minimo) * (double)ponto);
    return arredondar(faixa, total);
}

float faixa_aposta_posicao(const FaixaDeAposta *faixa, PokerChips total)
{
    double ponto;

    if (faixa == NULL || faixa->maximo <= faixa->minimo)
        return 1.0f;

    ponto = (double)(total - faixa->minimo) / (double)(faixa->maximo - faixa->minimo);
    return ponto < 0.0 ? 0.0f : (ponto > 1.0 ? 1.0f : (float)ponto);
}
