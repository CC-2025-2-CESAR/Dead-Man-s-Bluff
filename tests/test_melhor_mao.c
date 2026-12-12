#include "cards/lista_cartas.h"
#include "core/mao.h"
#include "gameplay/resultado_texto.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static Mao mao;

static PokerCard carta(int valor, PokerSuit naipe)
{
    return (PokerCard){valor, naipe};
}

static bool mesma_carta(PokerCard a, PokerCard b)
{
    return a.rank == b.rank && a.suit == b.suit;
}

/** Monta uma mão em andamento com as duas cartas do jogador e o board dado. */
static void montar(PokerCard a, PokerCard b, const PokerCard *board, size_t quantidade)
{
    memset(&mao, 0, sizeof mao);
    mao.situacao = MAO_EM_ANDAMENTO;
    mao.cartas[TORNEIO_ASSENTO_JOGADOR][0] = a;
    mao.cartas[TORNEIO_ASSENTO_JOGADOR][1] = b;
    mao.cartas[TORNEIO_ASSENTO_ADVERSARIO][0] = carta(2, POKER_CLUBS);
    mao.cartas[TORNEIO_ASSENTO_ADVERSARIO][1] = carta(3, POKER_CLUBS);
    memcpy(mao.board, board, quantidade * sizeof *board);
    mao.cartas_no_board = quantidade;
}

static bool esta_entre_as_disponiveis(PokerCard c)
{
    for (int i = 0; i < 2; i++)
        if (mesma_carta(c, mao.cartas[TORNEIO_ASSENTO_JOGADOR][i]))
            return true;
    for (size_t i = 0; i < mao.cartas_no_board; i++)
        if (mesma_carta(c, mao.board[i]))
            return true;
    return false;
}

static void conferir_ordem_decrescente(const PokerCard saida[5])
{
    for (int i = 0; i + 1 < 5; i++)
        CHECK(lista_cartas_comparar(saida[i], saida[i + 1]) > 0);
}

static void test_flop_com_par_mostra_so_as_cinco_cartas_do_par(void)
{
    PokerCard board[3] = { carta(7, POKER_CLUBS), carta(2, POKER_DIAMONDS), carta(9, POKER_SPADES) };
    PokerCard saida[5];
    PokerHandValue valor;

    montar(carta(13, POKER_SPADES), carta(13, POKER_HEARTS), board, 3);
    CHECK(mao_melhor_combinacao(&mao, TORNEIO_ASSENTO_JOGADOR, saida, &valor));
    CHECK(valor.category == POKER_ONE_PAIR);
    CHECK(valor.tiebreak[0] == 13);
    conferir_ordem_decrescente(saida);
    CHECK(saida[0].rank == 13 && saida[1].rank == 13);
    CHECK(saida[2].rank == 9 && saida[3].rank == 7 && saida[4].rank == 2);
}

static void test_turn_e_river_descartam_as_cartas_que_nao_entram(void)
{
    PokerCard board[5] = {
        carta(7, POKER_CLUBS), carta(2, POKER_DIAMONDS), carta(9, POKER_SPADES),
        carta(14, POKER_HEARTS), carta(4, POKER_CLUBS)
    };
    PokerCard saida[5];
    PokerHandValue valor;

    /* Turn: A entra no lugar do 2. */
    montar(carta(13, POKER_SPADES), carta(13, POKER_HEARTS), board, 4);
    CHECK(mao_melhor_combinacao(&mao, TORNEIO_ASSENTO_JOGADOR, saida, &valor));
    CHECK(valor.category == POKER_ONE_PAIR);
    CHECK(saida[0].rank == 14 && saida[1].rank == 13 && saida[2].rank == 13);
    CHECK(saida[3].rank == 9 && saida[4].rank == 7);
    conferir_ordem_decrescente(saida);

    /* River: o 4 não melhora nada; as cinco continuam as mesmas. */
    montar(carta(13, POKER_SPADES), carta(13, POKER_HEARTS), board, 5);
    CHECK(mao_melhor_combinacao(&mao, TORNEIO_ASSENTO_JOGADOR, saida, &valor));
    CHECK(saida[0].rank == 14 && saida[4].rank == 7);
    for (int i = 0; i < 5; i++)
        CHECK(esta_entre_as_disponiveis(saida[i]));
}

static void test_sequencia_baixa_poe_o_as_no_fim(void)
{
    PokerCard board[3] = { carta(3, POKER_SPADES), carta(4, POKER_HEARTS), carta(5, POKER_CLUBS) };
    PokerCard saida[5];
    PokerHandValue valor;

    montar(carta(14, POKER_CLUBS), carta(2, POKER_DIAMONDS), board, 3);
    CHECK(mao_melhor_combinacao(&mao, TORNEIO_ASSENTO_JOGADOR, saida, &valor));
    CHECK(valor.category == POKER_STRAIGHT);
    CHECK(valor.tiebreak[0] == 5);
    CHECK(saida[0].rank == 5 && saida[1].rank == 4 && saida[2].rank == 3);
    CHECK(saida[3].rank == 2 && saida[4].rank == 14);
}

static void test_pedidos_invalidos_sao_recusados(void)
{
    PokerCard board[3] = { carta(7, POKER_CLUBS), carta(2, POKER_DIAMONDS), carta(9, POKER_SPADES) };
    PokerCard saida[5];
    Mao vazia;

    memset(&vazia, 0, sizeof vazia);
    montar(carta(13, POKER_SPADES), carta(13, POKER_HEARTS), board, 3);

    CHECK(!mao_melhor_combinacao(NULL, TORNEIO_ASSENTO_JOGADOR, saida, NULL));
    CHECK(!mao_melhor_combinacao(&mao, TORNEIO_ASSENTO_JOGADOR, NULL, NULL));
    CHECK(!mao_melhor_combinacao(&mao, 2, saida, NULL));
    CHECK(!mao_melhor_combinacao(&mao, -1, saida, NULL));
    CHECK(!mao_melhor_combinacao(&vazia, TORNEIO_ASSENTO_JOGADOR, saida, NULL));

    /* Antes do flop não há combinação a mostrar. */
    mao.cartas_no_board = 2;
    CHECK(!mao_melhor_combinacao(&mao, TORNEIO_ASSENTO_JOGADOR, saida, NULL));
    mao.cartas_no_board = 0;
    CHECK(!mao_melhor_combinacao(&mao, TORNEIO_ASSENTO_JOGADOR, saida, NULL));

    /* O valor é opcional. */
    mao.cartas_no_board = 3;
    CHECK(mao_melhor_combinacao(&mao, TORNEIO_ASSENTO_JOGADOR, saida, NULL));
}

static unsigned proximo(unsigned *semente)
{
    *semente = *semente * 1664525u + 1013904223u;
    return *semente >> 8;
}

static void test_maos_aleatorias_batem_com_o_avaliador(void)
{
    unsigned semente = 12345u;

    for (int rodada = 0; rodada < 3000; rodada++) {
        PokerCard baralho[52];
        PokerCard saida[5];
        PokerHandValue valor, esperado;
        size_t no_board = 3u + (size_t)(rodada % 3);

        for (int i = 0; i < 52; i++)
            baralho[i] = carta(2 + i % 13, (PokerSuit)(i / 13));

        for (int i = 51; i > 0; i--) {
            int j = (int)(proximo(&semente) % (unsigned)(i + 1));
            PokerCard t = baralho[i];
            baralho[i] = baralho[j];
            baralho[j] = t;
        }

        montar(baralho[0], baralho[1], baralho + 2, no_board);
        CHECK(mao_melhor_combinacao(&mao, TORNEIO_ASSENTO_JOGADOR, saida, &valor));
        CHECK(poker_evaluate_holdem(mao.cartas[TORNEIO_ASSENTO_JOGADOR], mao.board, no_board, &esperado) == POKER_OK);
        CHECK(poker_compare(&valor, &esperado) == 0);

        /* As cinco saem das cartas à vista, sem repetir, e são as mesmas do avaliador. */
        for (int i = 0; i < 5; i++) {
            CHECK(esta_entre_as_disponiveis(saida[i]));
            CHECK(resultado_carta_na_combinacao(&esperado, saida[i]));
            for (int j = i + 1; j < 5; j++)
                CHECK(!mesma_carta(saida[i], saida[j]));
        }

        if (!((valor.category == POKER_STRAIGHT || valor.category == POKER_STRAIGHT_FLUSH) &&
              valor.tiebreak[0] == 5))
            conferir_ordem_decrescente(saida);
    }
}

static PokerHandValue avaliar(PokerCard a, PokerCard b, PokerCard c, PokerCard d, PokerCard e)
{
    PokerCard cartas[5] = { a, b, c, d, e };
    PokerHandValue valor;

    CHECK(poker_evaluate(cartas, 5, &valor) == POKER_OK);
    return valor;
}

static void conferir_nome(PokerHandValue valor, const char *esperado)
{
    char texto[RESULTADO_TEXTO_MAXIMO];

    resultado_nome_da_combinacao(&valor, texto, sizeof texto);
    if (strcmp(texto, esperado) != 0)
        fprintf(stderr, "nome: \"%s\" != \"%s\"\n", texto, esperado);
    CHECK(strcmp(texto, esperado) == 0);
}

static void conferir_motivo(PokerHandValue vencedora, PokerHandValue perdedora, const char *esperado)
{
    char texto[RESULTADO_TEXTO_MAXIMO];

    resultado_motivo_da_vitoria(&vencedora, &perdedora, texto, sizeof texto);
    if (strcmp(texto, esperado) != 0)
        fprintf(stderr, "motivo: \"%s\" != \"%s\"\n", texto, esperado);
    CHECK(strcmp(texto, esperado) == 0);
}

static void test_nomes_das_combinacoes(void)
{
    PokerHandValue par = avaliar(carta(13, 0), carta(13, 1), carta(9, 2), carta(7, 3), carta(2, 0));
    PokerHandValue dois = avaliar(carta(14, 0), carta(14, 1), carta(12, 2), carta(12, 3), carta(2, 0));
    PokerHandValue trinca = avaliar(carta(11, 0), carta(11, 1), carta(11, 2), carta(7, 3), carta(2, 0));
    PokerHandValue roda = avaliar(carta(14, 0), carta(2, 1), carta(3, 2), carta(4, 3), carta(5, 0));
    PokerHandValue flush = avaliar(carta(14, 1), carta(9, 1), carta(7, 1), carta(4, 1), carta(2, 1));
    PokerHandValue ate_a_dama = avaliar(carta(12, 0), carta(11, 1), carta(10, 2), carta(9, 3), carta(8, 0));
    PokerHandValue flush_da_dama = avaliar(carta(12, 1), carta(9, 1), carta(7, 1), carta(4, 1), carta(2, 1));
    PokerHandValue sf_da_dama = avaliar(carta(12, 2), carta(11, 2), carta(10, 2), carta(9, 2), carta(8, 2));
    PokerHandValue full = avaliar(carta(13, 0), carta(13, 1), carta(13, 2), carta(12, 3), carta(12, 0));
    PokerHandValue quadra = avaliar(carta(7, 0), carta(7, 1), carta(7, 2), carta(7, 3), carta(2, 0));
    PokerHandValue sf = avaliar(carta(9, 2), carta(8, 2), carta(7, 2), carta(6, 2), carta(5, 2));
    PokerHandValue royal = avaliar(carta(14, 2), carta(13, 2), carta(12, 2), carta(11, 2), carta(10, 2));
    PokerHandValue alta = avaliar(carta(14, 0), carta(10, 1), carta(8, 2), carta(5, 3), carta(3, 0));

    conferir_nome(par, "Par de Reis");
    conferir_nome(dois, "Dois pares: Ases e Damas");
    conferir_nome(trinca, "Trinca de Valetes");
    conferir_nome(roda, "Sequência até o Cinco");
    conferir_nome(flush, "Flush (Ás alto)");
    conferir_nome(full, "Full house: Reis e Damas");
    conferir_nome(quadra, "Quadra de Setes");
    conferir_nome(sf, "Straight flush até o Nove");
    conferir_nome(royal, "Royal flush");
    conferir_nome(alta, "Carta alta (Ás)");

    /* A Dama é a única carta feminina. */
    conferir_nome(ate_a_dama, "Sequência até a Dama");
    conferir_nome(flush_da_dama, "Flush (Dama alta)");
    conferir_nome(sf_da_dama, "Straight flush até a Dama");
}

static void test_motivos_da_vitoria(void)
{
    PokerHandValue trinca = avaliar(carta(11, 0), carta(11, 1), carta(11, 2), carta(7, 3), carta(2, 0));
    PokerHandValue dois = avaliar(carta(14, 0), carta(14, 1), carta(12, 2), carta(12, 3), carta(2, 0));
    PokerHandValue par_as = avaliar(carta(13, 0), carta(13, 1), carta(14, 2), carta(7, 3), carta(2, 0));
    PokerHandValue par_dama = avaliar(carta(13, 2), carta(13, 3), carta(12, 2), carta(7, 0), carta(2, 1));
    PokerHandValue par_reis = avaliar(carta(13, 0), carta(13, 1), carta(9, 2), carta(7, 3), carta(2, 0));
    PokerHandValue par_damas = avaliar(carta(12, 0), carta(12, 1), carta(9, 2), carta(7, 3), carta(2, 1));
    PokerHandValue alta_a = avaliar(carta(14, 0), carta(10, 1), carta(8, 2), carta(5, 3), carta(3, 0));
    PokerHandValue alta_b = avaliar(carta(14, 1), carta(10, 2), carta(8, 3), carta(5, 0), carta(2, 1));
    PokerHandValue igual = avaliar(carta(13, 2), carta(13, 3), carta(14, 0), carta(7, 1), carta(2, 2));

    conferir_motivo(trinca, dois, "Trinca vence Dois pares: a combinação é mais forte.");
    conferir_motivo(par_as, par_dama, "Mesma combinação (Par de Reis): o kicker Ás vence Dama.");
    conferir_motivo(par_reis, par_damas, "Par de Reis vence Par de Damas.");
    conferir_motivo(alta_a, alta_b, "Empate nas 4 cartas mais altas; na 5ª carta, Três vence Dois.");
    conferir_motivo(par_as, igual, "As duas mãos são iguais (Par de Reis): o pote é dividido.");
}

int main(void)
{
    test_flop_com_par_mostra_so_as_cinco_cartas_do_par();
    test_turn_e_river_descartam_as_cartas_que_nao_entram();
    test_sequencia_baixa_poe_o_as_no_fim();
    test_pedidos_invalidos_sao_recusados();
    test_maos_aleatorias_batem_com_o_avaliador();
    test_nomes_das_combinacoes();
    test_motivos_da_vitoria();
    puts("OK: melhor mão atual (cinco cartas do avaliador, Insertion Sort) e textos do resultado.");
    return EXIT_SUCCESS;
}
