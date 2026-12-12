#include "gameplay/resultado_texto.h"

#include <stdio.h>

static const char *const VALOR_NO_SINGULAR[] = {
    "Dois", "Três", "Quatro", "Cinco", "Seis", "Sete", "Oito", "Nove", "Dez",
    "Valete", "Dama", "Rei", "Ás"
};

static const char *const VALOR_NO_PLURAL[] = {
    "Dois", "Três", "Quatros", "Cincos", "Seis", "Setes", "Oitos", "Noves", "Dez",
    "Valetes", "Damas", "Reis", "Ases"
};

static const char *const CATEGORIAS[] = {
    "Carta alta", "Um par", "Dois pares", "Trinca", "Sequência", "Flush",
    "Full house", "Quadra", "Straight flush"
};

static bool valor_valido(int valor)
{
    return valor >= 2 && valor <= 14;
}

static const char *singular(int valor)
{
    return valor_valido(valor) ? VALOR_NO_SINGULAR[valor - 2] : "?";
}

/** A vogal do artigo e do adjetivo do valor: só a Dama é feminina. */
static const char *genero(int valor)
{
    return valor == 12 ? "a" : "o";
}

static const char *plural(int valor)
{
    return valor_valido(valor) ? VALOR_NO_PLURAL[valor - 2] : "?";
}

static const char *nome_da_categoria(PokerCategory categoria)
{
    return (unsigned)categoria < sizeof CATEGORIAS / sizeof CATEGORIAS[0] ? CATEGORIAS[categoria] : "?";
}

/**
 * Quantos valores do começo de tiebreak definem a combinação em si; os
 * seguintes são kickers, as cartas que só desempatam.
 */
static int valores_da_combinacao(PokerCategory categoria)
{
    switch (categoria) {
        case POKER_ONE_PAIR:
        case POKER_THREE_OF_A_KIND:
        case POKER_STRAIGHT:
        case POKER_FOUR_OF_A_KIND:
        case POKER_STRAIGHT_FLUSH:
            return 1;
        case POKER_TWO_PAIR:
        case POKER_FULL_HOUSE:
            return 2;
        case POKER_HIGH_CARD:
        case POKER_FLUSH:
        default:
            return 0;
    }
}

void resultado_nome_da_combinacao(const PokerHandValue *valor, char *saida, size_t tamanho)
{
    const int *t;

    if (saida == NULL || tamanho == 0)
        return;

    if (valor == NULL) {
        snprintf(saida, tamanho, "?");
        return;
    }

    t = valor->tiebreak;

    switch (valor->category) {
        case POKER_HIGH_CARD:
            snprintf(saida, tamanho, "Carta alta (%s)", singular(t[0]));
            break;
        case POKER_ONE_PAIR:
            snprintf(saida, tamanho, "Par de %s", plural(t[0]));
            break;
        case POKER_TWO_PAIR:
            snprintf(saida, tamanho, "Dois pares: %s e %s", plural(t[0]), plural(t[1]));
            break;
        case POKER_THREE_OF_A_KIND:
            snprintf(saida, tamanho, "Trinca de %s", plural(t[0]));
            break;
        case POKER_STRAIGHT:
            snprintf(saida, tamanho, "Sequência até %s %s", genero(t[0]), singular(t[0]));
            break;
        case POKER_FLUSH:
            snprintf(saida, tamanho, "Flush (%s alt%s)", singular(t[0]), genero(t[0]));
            break;
        case POKER_FULL_HOUSE:
            snprintf(saida, tamanho, "Full house: %s e %s", plural(t[0]), plural(t[1]));
            break;
        case POKER_FOUR_OF_A_KIND:
            snprintf(saida, tamanho, "Quadra de %s", plural(t[0]));
            break;
        case POKER_STRAIGHT_FLUSH:
            if (t[0] == 14)
                snprintf(saida, tamanho, "Royal flush");
            else
                snprintf(saida, tamanho, "Straight flush até %s %s", genero(t[0]), singular(t[0]));
            break;
        default:
            snprintf(saida, tamanho, "?");
            break;
    }
}

void resultado_motivo_da_vitoria(const PokerHandValue *vencedora,
                                 const PokerHandValue *perdedora,
                                 char *saida,
                                 size_t tamanho)
{
    char nome_vencedora[RESULTADO_TEXTO_MAXIMO];
    char nome_perdedora[RESULTADO_TEXTO_MAXIMO];
    int fixos;

    if (saida == NULL || tamanho == 0)
        return;

    if (vencedora == NULL || perdedora == NULL) {
        saida[0] = '\0';
        return;
    }

    resultado_nome_da_combinacao(vencedora, nome_vencedora, sizeof nome_vencedora);
    resultado_nome_da_combinacao(perdedora, nome_perdedora, sizeof nome_perdedora);

    if (vencedora->category != perdedora->category) {
        snprintf(saida, tamanho, "%s vence %s: a combinação é mais forte.",
                 nome_da_categoria(vencedora->category), nome_da_categoria(perdedora->category));
        return;
    }

    fixos = valores_da_combinacao(vencedora->category);

    for (int i = 0; i < 5; i++) {
        int a = vencedora->tiebreak[i];
        int b = perdedora->tiebreak[i];

        if (a == b)
            continue;

        if (i < fixos || (fixos == 0 && i == 0)) {
            snprintf(saida, tamanho, "%s vence %s.", nome_vencedora, nome_perdedora);
        } else if (fixos == 0) {
            /* Carta alta e flush: só as cartas, da maior para a menor, desempatam. */
            if (i == 1)
                snprintf(saida, tamanho, "Empate na carta mais alta; na 2ª carta, %s vence %s.", singular(a), singular(b));
            else
                snprintf(saida, tamanho, "Empate nas %d cartas mais altas; na %dª carta, %s vence %s.",
                         i, i + 1, singular(a), singular(b));
        } else {
            snprintf(saida, tamanho, "Mesma combinação (%s): o kicker %s vence %s.",
                     nome_vencedora, singular(a), singular(b));
        }
        return;
    }

    snprintf(saida, tamanho, "As duas mãos são iguais (%s): o pote é dividido.", nome_vencedora);
}

bool resultado_carta_na_combinacao(const PokerHandValue *valor, PokerCard carta)
{
    if (valor == NULL)
        return false;

    for (int i = 0; i < 5; i++) {
        if (valor->best[i].rank == carta.rank && valor->best[i].suit == carta.suit)
            return true;
    }

    return false;
}
