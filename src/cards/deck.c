#include "deck.h"

#include <stdlib.h>

struct CardNode {
    PokerCard card;
    struct CardNode *next;
};

void deck_free(Deck *deck)
{
    if (deck == NULL)
        return;

    CardNode *atual = deck->head;
    while (atual != NULL) {
        CardNode *next = atual->next;
        free(atual);
        atual = next;
    }

    deck->head = NULL;
    deck->tail = NULL;
    deck->count = 0;
}

bool deck_create(Deck *deck)
{
    if (deck == NULL || deck->head != NULL ||
        deck->tail != NULL || deck->count != 0)
        return false;

    for (int suit = POKER_CLUBS; suit <= POKER_SPADES; suit++) {
        for (int rank = 2; rank <= 14; rank++) {
            CardNode *new_node = malloc(sizeof *new_node);
            if (new_node == NULL) {
                deck_free(deck);
                return false;
            }

            new_node->card = (PokerCard){rank, (PokerSuit)suit};
            new_node->next = NULL;

            if (deck->head == NULL) {
                deck->head = new_node;
                deck->tail = new_node;
            } else {
                deck->tail->next = new_node;
                deck->tail = new_node;
            }

            deck->count++;
        }
    }

    return true;
}

void deck_shuffle(Deck *deck)
{
    if (deck == NULL || deck->count < 2 || deck->count > 52)
        return;

    /* Guarda os enderecos dos nos, sem copiar ou realocar cartas. */
    CardNode *nodes[52];
    CardNode *atual = deck->head;

    for (size_t i = 0; i < deck->count; i++) {
        if (atual == NULL)
            return;

        nodes[i] = atual;
        atual = atual->next;
    }

    /* Se sobraram nos, count esta inconsistente com a lista. */
    if (atual != NULL)
        return;

    /* Fisher-Yates: troca somente o conteudo card de cada no. */
    for (size_t indice_atual = deck->count - 1;
         indice_atual > 0;
         indice_atual--) {
        size_t indice_sorteado = (size_t)rand() % (indice_atual + 1);
        PokerCard temp = nodes[indice_atual]->card;
        nodes[indice_atual]->card = nodes[indice_sorteado]->card;
        nodes[indice_sorteado]->card = temp;
    }
}

bool deck_draw(Deck *deck, PokerCard *card)
{
    if (deck == NULL || card == NULL ||
        deck->head == NULL || deck->count == 0)
        return false;

    CardNode *first = deck->head;
    *card = first->card;
    deck->head = first->next;

    if (deck->head == NULL)
        deck->tail = NULL;

    deck->count--;
    free(first);
    return true;
}

bool deck_burn(Deck *deck)
{
    PokerCard discarded;
    return deck_draw(deck, &discarded);
}

bool deck_deal(Deck *deck, int dealer, PokerCard hole[2][2])
{
    if (deck == NULL || hole == NULL ||
        (dealer != 0 && dealer != 1) || deck->count < 4)
        return false;

    int other = 1 - dealer;

    for (int i = 0; i < 2; i++) {
        deck_draw(deck, &hole[dealer][i]);
        deck_draw(deck, &hole[other][i]);
    }

    return true;
}

bool deck_deal_board(Deck *deck,
                     PokerStreet street,
                     PokerCard board[5],
                     size_t *board_count)
{
    if (deck == NULL || board == NULL || board_count == NULL)
        return false;

    size_t expected;
    size_t deal_count;

    switch (street) {
        case POKER_FLOP:
            expected = 0;
            deal_count = 3;
            break;
        case POKER_TURN:
            expected = 3;
            deal_count = 1;
            break;
        case POKER_RIVER:
            expected = 4;
            deal_count = 1;
            break;
        default:
            return false;
    }

    /* Uma carta queimada + as comunitarias que serao reveladas. */
    if (*board_count != expected || deck->count < deal_count + 1)
        return false;

    deck_burn(deck);
    for (size_t i = 0; i < deal_count; i++)
        deck_draw(deck, &board[expected + i]);

    *board_count += deal_count;
    return true;
}

static bool carta_valida(PokerCard card)
{
    return card.rank >= 2 && card.rank <= 14 &&
           card.suit >= POKER_CLUBS && card.suit <= POKER_SPADES;
}

static CardNode *achar_carta(const Deck *deck, PokerCard card)
{
    for (CardNode *atual = deck->head; atual != NULL; atual = atual->next) {
        if (atual->card.rank == card.rank && atual->card.suit == card.suit)
            return atual;
    }

    return NULL;
}

bool deck_contains(const Deck *deck, PokerCard card)
{
    return deck != NULL && carta_valida(card) && achar_carta(deck, card) != NULL;
}

bool deck_remove_card(Deck *deck, PokerCard card)
{
    CardNode *anterior = NULL;
    CardNode *atual;

    if (deck == NULL || !carta_valida(card))
        return false;

    for (atual = deck->head; atual != NULL; atual = atual->next) {
        if (atual->card.rank == card.rank && atual->card.suit == card.suit)
            break;

        anterior = atual;
    }

    if (atual == NULL)
        return false;

    if (anterior == NULL)
        deck->head = atual->next;
    else
        anterior->next = atual->next;

    if (atual == deck->tail)
        deck->tail = anterior;

    deck->count--;
    free(atual);
    return true;
}

bool deck_exchange(Deck *deck, PokerCard take, PokerCard put)
{
    CardNode *no;

    if (deck == NULL || !carta_valida(take) || !carta_valida(put))
        return false;

    no = achar_carta(deck, take);

    if (no == NULL)
        return false;

    /* Devolver uma carta que ja esta no baralho criaria uma repetida. */
    if (!(take.rank == put.rank && take.suit == put.suit) && achar_carta(deck, put) != NULL)
        return false;

    no->card = put;
    return true;
}

bool deck_move_to_top(Deck *deck, const PokerCard *cards, size_t count)
{
    if (deck == NULL || (cards == NULL && count > 0) || count > deck->count)
        return false;

    /* Confere tudo antes de mexer, para uma recusa nao deixar o baralho pela metade. */
    for (size_t i = 0; i < count; i++) {
        if (!deck_contains(deck, cards[i]))
            return false;

        for (size_t j = 0; j < i; j++) {
            if (cards[j].rank == cards[i].rank && cards[j].suit == cards[i].suit)
                return false;
        }
    }

    /* Da ultima para a primeira: cada no vai para a frente, e cards[0] termina no topo. */
    for (size_t i = count; i > 0; i--) {
        CardNode *anterior = NULL;
        CardNode *atual = deck->head;

        while (atual->card.rank != cards[i - 1].rank || atual->card.suit != cards[i - 1].suit) {
            anterior = atual;
            atual = atual->next;
        }

        if (anterior == NULL)
            continue;

        anterior->next = atual->next;

        if (atual == deck->tail)
            deck->tail = anterior;

        atual->next = deck->head;
        deck->head = atual;
    }

    return true;
}
