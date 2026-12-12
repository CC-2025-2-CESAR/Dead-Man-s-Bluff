#include "core/mao.h"

#include "cards/lista_cartas.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

#define SEMENTES 120
#define LIMITE_DE_ACOES 1000
#define LIMITE_DE_MAOS 2000

static const PokerAction DESISTIR = {POKER_FOLD, 0};
static const PokerAction PASSAR = {POKER_CHECK, 0};
static const PokerAction PAGAR = {POKER_CALL, 0};
static const PokerAction ALL_IN = {POKER_ALL_IN, 0};

static unsigned proximo_aleatorio(unsigned *semente)
{
    *semente = *semente * 1664525u + 1013904223u;
    return *semente >> 8;
}

static bool registrar_carta(bool vistas[52], PokerCard carta)
{
    int indice = (int)carta.suit * 13 + carta.rank - 2;

    if (carta.rank < 2 || carta.rank > 14 || indice < 0 || indice >= 52 ||
        vistas[indice]) {
        return false;
    }

    vistas[indice] = true;
    return true;
}

static bool cartas_distintas(const Mao *mao)
{
    bool vistas[52] = {false};

    for (int assento = 0; assento < 2; assento++) {
        for (int i = 0; i < 2; i++) {
            if (!registrar_carta(vistas, mao->cartas[assento][i])) {
                return false;
            }
        }
    }

    for (size_t i = 0; i < mao->cartas_no_board; i++) {
        if (!registrar_carta(vistas, mao->board[i])) {
            return false;
        }
    }

    return true;
}

static unsigned vencedores_esperados(const Mao *mao)
{
    PokerHandValue valor[2];

    CHECK(mao->cartas_no_board == MAO_CARTAS_NO_BOARD);

    for (int assento = 0; assento < 2; assento++) {
        CHECK(poker_evaluate_holdem(
                  mao->cartas[assento],
                  mao->board,
                  MAO_CARTAS_NO_BOARD,
                  &valor[assento]
              ) == POKER_OK);
    }

    int comparacao = poker_compare(&valor[0], &valor[1]);

    return comparacao > 0 ? 1u : comparacao < 0 ? 2u : 3u;
}

static PokerChips soma_das_fichas(const Mao *mao)
{
    return mao->mesa.player[0].chips + mao->mesa.player[1].chips;
}

static bool mesma_carta(PokerCard a, PokerCard b)
{
    return a.rank == b.rank && a.suit == b.suit;
}

static bool aparece_uma_vez(const PokerCard *cartas, size_t quantidade, PokerCard carta)
{
    size_t vezes = 0;

    for (size_t i = 0; i < quantidade; i++) {
        if (mesma_carta(cartas[i], carta)) {
            vezes++;
        }
    }

    return vezes == 1;
}

static void conferir_cartas_ordenadas(const Mao *mao)
{
    for (int assento = 0; assento < 2; assento++) {
        PokerCard saida[MAO_CARTAS_ORDENADAS];
        size_t esperadas = 2 + mao->cartas_no_board;

        CHECK(mao_cartas_ordenadas(mao, assento, saida) == esperadas);

        for (size_t i = 1; i < esperadas; i++) {
            CHECK(lista_cartas_comparar(saida[i - 1], saida[i]) > 0);
        }

        CHECK(aparece_uma_vez(saida, esperadas, mao->cartas[assento][0]));
        CHECK(aparece_uma_vez(saida, esperadas, mao->cartas[assento][1]));

        for (size_t i = 0; i < mao->cartas_no_board; i++) {
            CHECK(aparece_uma_vez(saida, esperadas, mao->board[i]));
        }

        if (mao->cartas_no_board >= 3) {
            PokerHandValue pelas_cartas;
            PokerHandValue pela_ordenada;

            CHECK(poker_evaluate_holdem(
                      mao->cartas[assento],
                      mao->board,
                      mao->cartas_no_board,
                      &pelas_cartas
                  ) == POKER_OK);
            CHECK(poker_evaluate(saida, esperadas, &pela_ordenada) == POKER_OK);
            CHECK(poker_compare(&pelas_cartas, &pela_ordenada) == 0);
        }
    }
}

static void conferir_showdown_completo(
    const Mao *mao,
    PokerChips total,
    PokerStreet rua_do_all_in
)
{
    CHECK(mao->situacao == MAO_ENCERRADA);
    CHECK(mao->mesa.phase == POKER_SETTLED);
    CHECK(mao->resultado.showdown);
    CHECK(mao->cartas_no_board == MAO_CARTAS_NO_BOARD);
    CHECK(mao->mesa.street == rua_do_all_in);
    CHECK(mao->baralho.head == NULL && mao->baralho.count == 0);
    CHECK(cartas_distintas(mao));
    CHECK(mao->resultado.winners == vencedores_esperados(mao));
    CHECK(soma_das_fichas(mao) == total);
}

static void test_iniciar_posta_blinds_e_da_a_vez_ao_dealer(void)
{
    Torneio torneio;
    Mao mao = {0};

    torneio_iniciar(&torneio);
    srand(1);

    CHECK(mao_iniciar(&mao, &torneio));
    CHECK(mao.situacao == MAO_EM_ANDAMENTO);
    CHECK(mao.mesa.phase == POKER_ACTING);
    CHECK(mao.mesa.dealer == torneio.dealer);
    CHECK(mao.mesa.actor == torneio.dealer);
    CHECK(mao.mesa.player[TORNEIO_ASSENTO_JOGADOR].chips == 2000 - 10);
    CHECK(mao.mesa.player[TORNEIO_ASSENTO_ADVERSARIO].chips == 2000 - 20);
    CHECK(mao.cartas_no_board == 0);
    CHECK(mao.baralho.count == 48);
    CHECK(cartas_distintas(&mao));

    mao_liberar(&mao);
}

static void test_iniciar_recusa_pedidos_invalidos(void)
{
    Torneio torneio;
    Mao mao = {0};

    torneio_iniciar(&torneio);

    CHECK(!mao_iniciar(NULL, &torneio));
    CHECK(!mao_iniciar(&mao, NULL));

    torneio.situacao = TORNEIO_JOGADOR_FALIDO;
    CHECK(!mao_iniciar(&mao, &torneio));
    torneio.situacao = TORNEIO_CONFRONTO_VENCIDO;
    CHECK(!mao_iniciar(&mao, &torneio));
    torneio.situacao = TORNEIO_CAMPEAO;
    CHECK(!mao_iniciar(&mao, &torneio));
    CHECK(mao.situacao == MAO_VAZIA);

    torneio.situacao = TORNEIO_EM_ANDAMENTO;
    torneio.fichas_jogador = 0;
    CHECK(!mao_iniciar(&mao, &torneio));
    CHECK(mao.situacao == MAO_VAZIA);
    CHECK(mao.baralho.head == NULL && mao.baralho.count == 0);
}

static void test_desistencia_no_preflop_e_registro(void)
{
    Torneio torneio;
    Mao mao = {0};

    torneio_iniciar(&torneio);
    srand(2);

    CHECK(mao_iniciar(&mao, &torneio));
    CHECK(mao_agir(&mao, DESISTIR) == POKER_OK);
    CHECK(mao.situacao == MAO_ENCERRADA);
    CHECK(mao.mesa.phase == POKER_SETTLED);
    CHECK(!mao.resultado.showdown);
    CHECK(mao.resultado.winners == 2u);
    CHECK(mao.cartas_no_board == 0);
    CHECK(mao.baralho.head == NULL && mao.baralho.count == 0);
    CHECK(mao.mesa.player[0].chips == 1990);
    CHECK(mao.mesa.player[1].chips == 2010);

    CHECK(mao_registrar_no_torneio(&mao, &torneio));
    CHECK(mao.situacao == MAO_REGISTRADA);
    CHECK(!mao_registrar_no_torneio(&mao, &torneio));
    CHECK(torneio.fichas_jogador == 1990 && torneio.fichas_adversario == 2010);
    CHECK(torneio.maos_jogadas == 1);
    CHECK(torneio.dealer == TORNEIO_ASSENTO_ADVERSARIO);

    CHECK(mao_iniciar(&mao, &torneio));
    CHECK(mao.situacao == MAO_EM_ANDAMENTO);
    CHECK(mao.mesa.dealer == TORNEIO_ASSENTO_ADVERSARIO);
    CHECK(mao.mesa.actor == TORNEIO_ASSENTO_ADVERSARIO);
    CHECK(mao.mesa.player[TORNEIO_ASSENTO_ADVERSARIO].chips == 2010 - 10);
    CHECK(mao.mesa.player[TORNEIO_ASSENTO_JOGADOR].chips == 1990 - 20);
    CHECK(mao_agir(&mao, DESISTIR) == POKER_OK);
    CHECK(mao.resultado.winners == 1u);
    CHECK(mao_registrar_no_torneio(&mao, &torneio));
    CHECK(torneio.fichas_jogador == 2000 && torneio.fichas_adversario == 2000);
    CHECK(torneio.maos_jogadas == 2);
    CHECK(torneio.dealer == TORNEIO_ASSENTO_JOGADOR);
}

static void test_registro_so_depois_de_encerrar(void)
{
    Torneio torneio;
    Mao mao = {0};

    torneio_iniciar(&torneio);
    srand(3);

    CHECK(!mao_registrar_no_torneio(&mao, &torneio));
    CHECK(!mao_registrar_no_torneio(NULL, &torneio));
    CHECK(mao_iniciar(&mao, &torneio));
    CHECK(!mao_registrar_no_torneio(&mao, &torneio));
    CHECK(!mao_registrar_no_torneio(&mao, NULL));
    CHECK(torneio.maos_jogadas == 0);

    mao_liberar(&mao);
}

static void test_acao_recusada_nao_altera_a_mao(void)
{
    Torneio torneio;
    Mao mao = {0};

    torneio_iniciar(&torneio);
    srand(4);
    CHECK(mao_iniciar(&mao, &torneio));

    CHECK(mao_agir(&mao, PASSAR) == POKER_ERR_ACTION);
    CHECK(mao_agir(&mao, (PokerAction){POKER_RAISE, 21}) == POKER_ERR_ACTION);
    CHECK(mao_agir(&mao, (PokerAction){POKER_CALL, 5}) == POKER_ERR_ACTION);

    CHECK(mao.situacao == MAO_EM_ANDAMENTO);
    CHECK(mao.mesa.phase == POKER_ACTING);
    CHECK(mao.mesa.actor == TORNEIO_ASSENTO_JOGADOR);
    CHECK(mao.mesa.player[0].chips == 1990 && mao.mesa.player[1].chips == 1980);
    CHECK(mao.mesa.current_bet == 20);
    CHECK(mao.cartas_no_board == 0 && mao.baralho.count == 48);

    CHECK(mao_agir(&mao, PAGAR) == POKER_OK);
    CHECK(mao.mesa.actor == TORNEIO_ASSENTO_ADVERSARIO);

    mao_liberar(&mao);
}

static void test_agir_sem_mao_em_andamento(void)
{
    Torneio torneio;
    Mao vazia = {0};
    Mao mao = {0};

    torneio_iniciar(&torneio);
    srand(5);

    CHECK(mao_agir(NULL, PAGAR) == POKER_ERR_ARGUMENT);
    CHECK(mao_agir(&vazia, PAGAR) == POKER_ERR_STATE);

    CHECK(mao_iniciar(&mao, &torneio));
    CHECK(mao_agir(&mao, DESISTIR) == POKER_OK);
    CHECK(mao_agir(&mao, PAGAR) == POKER_ERR_STATE);
    CHECK(mao_registrar_no_torneio(&mao, &torneio));
    CHECK(mao_agir(&mao, PAGAR) == POKER_ERR_STATE);
}

static void test_mao_ate_o_river_sem_aumentos(void)
{
    for (int semente = 1; semente <= SEMENTES; semente++) {
        Torneio torneio;
        Mao mao = {0};
        PokerChips esperado[2];
        unsigned vencedores;

        torneio_iniciar(&torneio);
        srand((unsigned)semente);
        CHECK(mao_iniciar(&mao, &torneio));

        CHECK(mao_agir(&mao, PAGAR) == POKER_OK);
        CHECK(mao.mesa.actor == TORNEIO_ASSENTO_ADVERSARIO);
        CHECK(mao_agir(&mao, PASSAR) == POKER_OK);

        CHECK(mao.mesa.street == POKER_FLOP);
        CHECK(mao.cartas_no_board == 3 && mao.baralho.count == 44);
        conferir_cartas_ordenadas(&mao);
        CHECK(mao.mesa.actor == 1 - torneio.dealer);
        CHECK(mao_agir(&mao, PASSAR) == POKER_OK);
        CHECK(mao_agir(&mao, PASSAR) == POKER_OK);

        CHECK(mao.mesa.street == POKER_TURN);
        CHECK(mao.cartas_no_board == 4 && mao.baralho.count == 42);
        conferir_cartas_ordenadas(&mao);
        CHECK(mao_agir(&mao, PASSAR) == POKER_OK);
        CHECK(mao_agir(&mao, PASSAR) == POKER_OK);

        CHECK(mao.mesa.street == POKER_RIVER);
        CHECK(mao.cartas_no_board == 5 && mao.baralho.count == 40);
        conferir_cartas_ordenadas(&mao);
        CHECK(mao.situacao == MAO_EM_ANDAMENTO);
        CHECK(mao_agir(&mao, PASSAR) == POKER_OK);
        CHECK(mao.situacao == MAO_EM_ANDAMENTO);
        CHECK(mao_agir(&mao, PASSAR) == POKER_OK);

        conferir_showdown_completo(&mao, 4000, POKER_RIVER);
        conferir_cartas_ordenadas(&mao);
        CHECK(mao.resultado.pot == 40);

        vencedores = mao.resultado.winners;
        esperado[0] = vencedores == 1u ? 2020 : vencedores == 2u ? 1980 : 2000;
        esperado[1] = 4000 - esperado[0];
        CHECK(mao.mesa.player[0].chips == esperado[0]);
        CHECK(mao.mesa.player[1].chips == esperado[1]);

        CHECK(mao_registrar_no_torneio(&mao, &torneio));
        CHECK(torneio.fichas_jogador == esperado[0]);
        CHECK(torneio.fichas_adversario == esperado[1]);
        CHECK(torneio.situacao == TORNEIO_EM_ANDAMENTO);
    }
}

static void conferir_all_in_e_registro(
    Mao *mao,
    Torneio *torneio,
    PokerStreet rua,
    int vitorias[2]
)
{
    unsigned vencedores;

    conferir_showdown_completo(mao, 4000, rua);
    CHECK(mao->resultado.pot == 4000);

    vencedores = mao->resultado.winners;
    CHECK(mao->mesa.player[0].chips ==
          (vencedores == 1u ? 4000 : vencedores == 2u ? 0 : 2000));

    if (vencedores == 1u) {
        vitorias[0]++;
    } else if (vencedores == 2u) {
        vitorias[1]++;
    }

    CHECK(mao_registrar_no_torneio(mao, torneio));
    CHECK(torneio->situacao ==
          (vencedores == 1u ? TORNEIO_CONFRONTO_VENCIDO :
           vencedores == 2u ? TORNEIO_JOGADOR_FALIDO :
           TORNEIO_EM_ANDAMENTO));
}

static void test_all_in_antes_do_river_completa_o_board(void)
{
    int vitorias[2] = {0, 0};

    for (int semente = 1; semente <= SEMENTES; semente++) {
        Torneio torneio;
        Mao mao = {0};

        torneio_iniciar(&torneio);
        srand((unsigned)semente);
        CHECK(mao_iniciar(&mao, &torneio));
        CHECK(mao_agir(&mao, ALL_IN) == POKER_OK);
        CHECK(mao.situacao == MAO_EM_ANDAMENTO);
        CHECK(mao_agir(&mao, PAGAR) == POKER_OK);
        conferir_all_in_e_registro(&mao, &torneio, POKER_PREFLOP, vitorias);
    }

    for (int semente = 1; semente <= SEMENTES; semente++) {
        Torneio torneio;
        Mao mao = {0};

        torneio_iniciar(&torneio);
        srand((unsigned)semente);
        CHECK(mao_iniciar(&mao, &torneio));
        CHECK(mao_agir(&mao, PAGAR) == POKER_OK);
        CHECK(mao_agir(&mao, PASSAR) == POKER_OK);
        CHECK(mao.cartas_no_board == 3);
        CHECK(mao_agir(&mao, ALL_IN) == POKER_OK);
        CHECK(mao.situacao == MAO_EM_ANDAMENTO);
        CHECK(mao_agir(&mao, PAGAR) == POKER_OK);
        conferir_all_in_e_registro(&mao, &torneio, POKER_FLOP, vitorias);
    }

    for (int semente = 1; semente <= SEMENTES; semente++) {
        Torneio torneio;
        Mao mao = {0};

        torneio_iniciar(&torneio);
        srand((unsigned)semente);
        CHECK(mao_iniciar(&mao, &torneio));
        CHECK(mao_agir(&mao, PAGAR) == POKER_OK);
        CHECK(mao_agir(&mao, PASSAR) == POKER_OK);
        CHECK(mao_agir(&mao, PASSAR) == POKER_OK);
        CHECK(mao_agir(&mao, PASSAR) == POKER_OK);
        CHECK(mao.cartas_no_board == 4);
        CHECK(mao_agir(&mao, ALL_IN) == POKER_OK);
        CHECK(mao.situacao == MAO_EM_ANDAMENTO);
        CHECK(mao_agir(&mao, PAGAR) == POKER_OK);
        conferir_all_in_e_registro(&mao, &torneio, POKER_TURN, vitorias);
    }

    CHECK(vitorias[0] > 0 && vitorias[1] > 0);
}

static void test_stack_menor_que_o_blind_resolve_ao_iniciar(void)
{
    PokerChips stacks_curtos[] = {10, 5, 1};

    for (size_t i = 0; i < sizeof stacks_curtos / sizeof stacks_curtos[0]; i++) {
        for (int assento = 0; assento < 2; assento++) {
            Torneio torneio;
            Mao mao = {0};
            PokerChips total;

            torneio_iniciar(&torneio);
            if (assento == TORNEIO_ASSENTO_JOGADOR) {
                torneio.fichas_jogador = stacks_curtos[i];
            } else {
                torneio.fichas_adversario = stacks_curtos[i];
            }
            total = torneio.fichas_jogador + torneio.fichas_adversario;
            srand((unsigned)(10 + i));

            CHECK(mao_iniciar(&mao, &torneio));
            conferir_showdown_completo(&mao, total, POKER_PREFLOP);
            CHECK(mao_registrar_no_torneio(&mao, &torneio));
            CHECK(torneio.maos_jogadas == 1);
        }
    }
}

static void test_stack_entre_small_e_big_blind_exige_resposta(void)
{
    Torneio torneio;
    Mao mao = {0};
    PokerLegalActions legais;

    torneio_iniciar(&torneio);
    torneio.fichas_adversario = 15;
    srand(7);

    CHECK(mao_iniciar(&mao, &torneio));
    CHECK(mao.situacao == MAO_EM_ANDAMENTO);
    CHECK(mao.mesa.actor == TORNEIO_ASSENTO_JOGADOR);
    CHECK(mao.mesa.player[TORNEIO_ASSENTO_ADVERSARIO].chips == 0);
    CHECK(poker_legal_actions(&mao.mesa, TORNEIO_ASSENTO_JOGADOR, &legais) == POKER_OK);
    CHECK(legais.call && legais.call_cost == 5);

    CHECK(mao_agir(&mao, PAGAR) == POKER_OK);
    conferir_showdown_completo(&mao, 2015, POKER_PREFLOP);
    CHECK(mao.resultado.pot == 30);
    CHECK(mao_registrar_no_torneio(&mao, &torneio));
}

static void test_liberar_mao_abandonada(void)
{
    Torneio torneio;
    Mao mao = {0};

    torneio_iniciar(&torneio);
    srand(8);

    mao_liberar(NULL);
    mao_liberar(&mao);
    CHECK(mao.situacao == MAO_VAZIA);

    CHECK(mao_iniciar(&mao, &torneio));
    CHECK(mao.baralho.count == 48);
    mao_liberar(&mao);
    mao_liberar(&mao);
    CHECK(mao.baralho.head == NULL && mao.baralho.count == 0);
    CHECK(mao.situacao == MAO_VAZIA);
    CHECK(mao_agir(&mao, PAGAR) == POKER_ERR_STATE);

    CHECK(mao_iniciar(&mao, &torneio));
    CHECK(mao_iniciar(&mao, &torneio));
    CHECK(mao.situacao == MAO_EM_ANDAMENTO);
    CHECK(mao.baralho.count == 48);
    mao_liberar(&mao);
}

static void test_cartas_ordenadas_recusa_pedidos_invalidos(void)
{
    Torneio torneio;
    Mao vazia = {0};
    Mao mao = {0};
    PokerCard saida[MAO_CARTAS_ORDENADAS];
    PokerCard marca = {99, POKER_CLUBS};

    for (size_t i = 0; i < MAO_CARTAS_ORDENADAS; i++) {
        saida[i] = marca;
    }

    CHECK(mao_cartas_ordenadas(&vazia, TORNEIO_ASSENTO_JOGADOR, saida) == 0);
    CHECK(mao_cartas_ordenadas(NULL, TORNEIO_ASSENTO_JOGADOR, saida) == 0);

    torneio_iniciar(&torneio);
    srand(3);
    CHECK(mao_iniciar(&mao, &torneio));

    CHECK(mao_cartas_ordenadas(&mao, TORNEIO_ASSENTO_JOGADOR, NULL) == 0);
    CHECK(mao_cartas_ordenadas(&mao, -1, saida) == 0);
    CHECK(mao_cartas_ordenadas(&mao, 2, saida) == 0);

    for (size_t i = 0; i < MAO_CARTAS_NO_BOARD; i++) {
        mao.board[i] = (PokerCard){8 + (int)i, POKER_HEARTS};
    }

    mao.cartas_no_board = MAO_CARTAS_NO_BOARD + 1;
    CHECK(mao_cartas_ordenadas(&mao, TORNEIO_ASSENTO_JOGADOR, saida) == 0);
    mao.cartas_no_board = 0;

    for (size_t i = 0; i < MAO_CARTAS_ORDENADAS; i++) {
        CHECK(mesma_carta(saida[i], marca));
    }

    CHECK(mao_cartas_ordenadas(&mao, TORNEIO_ASSENTO_JOGADOR, saida) == 2);
    CHECK(mao_cartas_ordenadas(&mao, TORNEIO_ASSENTO_ADVERSARIO, saida) == 2);

    mao_liberar(&mao);
    CHECK(mao.situacao == MAO_VAZIA);
    CHECK(mao_cartas_ordenadas(&mao, TORNEIO_ASSENTO_JOGADOR, saida) == 0);
}

static void test_cartas_ordenadas_com_mao_invalida_nao_vaza(void)
{
    Torneio torneio;
    Mao mao = {0};
    PokerCard saida[MAO_CARTAS_ORDENADAS];

    torneio_iniciar(&torneio);
    srand(5);
    CHECK(mao_iniciar(&mao, &torneio));

    mao.cartas[TORNEIO_ASSENTO_JOGADOR][1].rank = 1;
    CHECK(mao_cartas_ordenadas(&mao, TORNEIO_ASSENTO_JOGADOR, saida) == 0);
    CHECK(mao_cartas_ordenadas(&mao, TORNEIO_ASSENTO_ADVERSARIO, saida) == 2);

    mao.cartas[TORNEIO_ASSENTO_JOGADOR][1].rank = 7;
    mao.cartas_no_board = 1;
    mao.board[0].rank = 99;
    CHECK(mao_cartas_ordenadas(&mao, TORNEIO_ASSENTO_JOGADOR, saida) == 0);

    mao.cartas_no_board = 0;
    mao_liberar(&mao);
}

static void test_mao_registra_as_acoes_aplicadas(void)
{
    Torneio torneio;
    Mao mao = {0};

    torneio_iniciar(&torneio);
    srand(2);
    CHECK(mao_iniciar(&mao, &torneio));
    CHECK(mao.quantidade_de_acoes == 0 && !mao.acoes_perdidas);

    CHECK(mao_agir(&mao, (PokerAction){POKER_CHECK, 0}) != POKER_OK);
    CHECK(mao.quantidade_de_acoes == 0);

    CHECK(mao_agir(&mao, PAGAR) == POKER_OK);
    CHECK(mao.quantidade_de_acoes == 1);
    CHECK(mao.acoes[0].type == POKER_CALL && mao.acoes[0].total == 0);

    CHECK(mao_agir(&mao, (PokerAction){POKER_RAISE, 60}) == POKER_OK);
    CHECK(mao.quantidade_de_acoes == 2);
    CHECK(mao.acoes[1].type == POKER_RAISE && mao.acoes[1].total == 60);

    CHECK(mao_agir(&mao, (PokerAction){POKER_CHECK, 0}) != POKER_OK);
    CHECK(mao.quantidade_de_acoes == 2);

    CHECK(mao_agir(&mao, DESISTIR) == POKER_OK);
    CHECK(mao.situacao == MAO_ENCERRADA);
    CHECK(mao.quantidade_de_acoes == 3);
    CHECK(mao.acoes[2].type == POKER_FOLD);
    CHECK(mao_agir(&mao, DESISTIR) == POKER_ERR_STATE);
    CHECK(mao.quantidade_de_acoes == 3);

    CHECK(mao_registrar_no_torneio(&mao, &torneio));
    CHECK(mao_iniciar(&mao, &torneio));
    CHECK(mao.quantidade_de_acoes == 0 && !mao.acoes_perdidas);
    mao_liberar(&mao);
}

static void test_mao_avisa_quando_as_acoes_passam_do_limite(void)
{
    Torneio torneio;
    Mao mao = {0};

    torneio_iniciar(&torneio);
    srand(2);
    CHECK(mao_iniciar(&mao, &torneio));

    mao.quantidade_de_acoes = MAO_ACOES_MAXIMAS - 1;
    CHECK(mao_agir(&mao, PAGAR) == POKER_OK);
    CHECK(mao.quantidade_de_acoes == MAO_ACOES_MAXIMAS && !mao.acoes_perdidas);
    CHECK(mao.acoes[MAO_ACOES_MAXIMAS - 1].type == POKER_CALL);

    CHECK(mao_agir(&mao, PASSAR) == POKER_OK);
    CHECK(mao.quantidade_de_acoes == MAO_ACOES_MAXIMAS && mao.acoes_perdidas);
    CHECK(mao.acoes[MAO_ACOES_MAXIMAS - 1].type == POKER_CALL);

    CHECK(mao_iniciar(&mao, &torneio));
    CHECK(mao.quantidade_de_acoes == 0 && !mao.acoes_perdidas);
    mao_liberar(&mao);
}

static PokerAction escolher_acao_aleatoria(const Mao *mao, unsigned *semente)
{
    PokerLegalActions legais;
    unsigned sorteio = proximo_aleatorio(semente) % 100;

    CHECK(poker_legal_actions(&mao->mesa, mao->mesa.actor, &legais) == POKER_OK);

    if (sorteio < 6) {
        return DESISTIR;
    }

    if (sorteio < 14 && legais.all_in) {
        return ALL_IN;
    }

    if (sorteio < 40 && (legais.bet || legais.raise)) {
        PokerChips faixa = legais.max_total - legais.min_total + 1;
        PokerChips total = legais.min_total +
            (PokerChips)(proximo_aleatorio(semente) % (unsigned)faixa);

        return (PokerAction){legais.bet ? POKER_BET : POKER_RAISE, total};
    }

    return legais.check ? PASSAR : PAGAR;
}

static void jogar_mao_aleatoria(Mao *mao, unsigned *semente)
{
    for (int acoes = 0; acoes < LIMITE_DE_ACOES; acoes++) {
        conferir_cartas_ordenadas(mao);

        if (mao->situacao != MAO_EM_ANDAMENTO) {
            return;
        }

        CHECK(mao_agir(mao, escolher_acao_aleatoria(mao, semente)) == POKER_OK);
    }

    CHECK(mao->situacao != MAO_EM_ANDAMENTO);
}

static bool iniciar_com_semente(Mao *mao, unsigned semente, const MaoAjustes *ajustes, FilaEventos *fila)
{
    Torneio torneio;

    torneio_iniciar(&torneio);
    srand(semente);
    return mao_iniciar_com_ajustes(mao, &torneio, fila, ajustes);
}

/** Esvazia o baralho da mão e devolve a primeira e a última carta que ele daria. */
static void primeira_e_ultima_do_baralho(Mao *mao, PokerCard *primeira, PokerCard *ultima)
{
    PokerCard carta;
    size_t total = mao->baralho.count;

    CHECK(total > 2);

    for (size_t i = 0; i < total; i++) {
        CHECK(deck_draw(&mao->baralho, &carta));

        if (i == 0) {
            *primeira = carta;
        }
    }

    *ultima = carta;
}

/** Faz o jogador pagar e o adversário passar, o que leva o pré-flop ao flop. */
static void ir_ao_flop(Mao *mao)
{
    CHECK(mao->mesa.actor == TORNEIO_ASSENTO_JOGADOR);
    CHECK(mao_agir(mao, PAGAR) == POKER_OK);
    CHECK(mao_agir(mao, PASSAR) == POKER_OK);
    CHECK(mao->cartas_no_board == 3 && mao->situacao == MAO_EM_ANDAMENTO);
}

static void test_carta_reservada_fica_fora_do_baralho_e_da_mesa(void)
{
    MaoAjustes ajustes = {.reservar_carta = true, .carta_reservada = {2, POKER_CLUBS}};
    PokerCard invalida = {1, POKER_CLUBS};

    for (unsigned semente = 1; semente <= SEMENTES; semente++) {
        Mao mao = {0};
        unsigned sorteio = semente * 7u;

        CHECK(iniciar_com_semente(&mao, semente, &ajustes, NULL));
        CHECK(mao.baralho.count == 47);
        CHECK(!deck_contains(&mao.baralho, ajustes.carta_reservada));
        CHECK(cartas_distintas(&mao));

        jogar_mao_aleatoria(&mao, &sorteio);
        CHECK(mao.situacao == MAO_ENCERRADA);
        CHECK(cartas_distintas(&mao));

        for (int assento = 0; assento < 2; assento++) {
            for (int i = 0; i < 2; i++) {
                CHECK(!mesma_carta(mao.cartas[assento][i], ajustes.carta_reservada));
            }
        }

        for (size_t i = 0; i < mao.cartas_no_board; i++) {
            CHECK(!mesma_carta(mao.board[i], ajustes.carta_reservada));
        }

        mao_liberar(&mao);
    }

    {
        Mao mao = {0};

        ajustes.carta_reservada = invalida;
        CHECK(!iniciar_com_semente(&mao, 1, &ajustes, NULL));
        CHECK(mao.situacao == MAO_VAZIA && mao.baralho.head == NULL);
        ajustes.reservar_carta = false;
        CHECK(iniciar_com_semente(&mao, 1, &ajustes, NULL));
        CHECK(mao.baralho.count == 48);
        mao_liberar(&mao);
    }
}

static void test_carta_dada_ao_jogador_troca_a_primeira_carta_dele(void)
{
    for (unsigned semente = 1; semente <= SEMENTES; semente++) {
        Mao referencia = {0};
        Mao mao = {0};
        MaoAjustes ajustes = {.dar_carta_ao_jogador = true};
        FilaEventos fila;
        EventoJogo evento;
        PokerCard primeira;
        PokerCard ultima;
        PokerCard antiga;
        bool achou_evento = false;

        CHECK(iniciar_com_semente(&referencia, semente, NULL, NULL));
        antiga = referencia.cartas[TORNEIO_ASSENTO_JOGADOR][0];
        primeira_e_ultima_do_baralho(&referencia, &primeira, &ultima);

        /* A carta do fundo do baralho nunca foi dada: a troca funciona. */
        ajustes.carta_para_o_jogador = ultima;
        fila_eventos_iniciar(&fila);
        CHECK(iniciar_com_semente(&mao, semente, &ajustes, &fila));
        CHECK(mao.carta_do_jogador == MAO_AJUSTE_APLICADO);
        CHECK(mesma_carta(mao.cartas[TORNEIO_ASSENTO_JOGADOR][0], ultima));
        CHECK(mesma_carta(mao.cartas[TORNEIO_ASSENTO_JOGADOR][1], referencia.cartas[TORNEIO_ASSENTO_JOGADOR][1]));
        CHECK(mesma_carta(mao.cartas[TORNEIO_ASSENTO_ADVERSARIO][0], referencia.cartas[TORNEIO_ASSENTO_ADVERSARIO][0]));
        CHECK(mesma_carta(mao.cartas[TORNEIO_ASSENTO_ADVERSARIO][1], referencia.cartas[TORNEIO_ASSENTO_ADVERSARIO][1]));
        CHECK(cartas_distintas(&mao));
        CHECK(mao.baralho.count == 48);
        CHECK(!deck_contains(&mao.baralho, ultima));
        CHECK(deck_contains(&mao.baralho, antiga));

        while (fila_eventos_retirar(&fila, &evento)) {
            if (evento.tipo == EVENTO_CARTAS_DISTRIBUIDAS &&
                evento.cartas_distribuidas.assento == TORNEIO_ASSENTO_JOGADOR) {
                CHECK(mesma_carta(evento.cartas_distribuidas.cartas[0], ultima));
                achou_evento = true;
            }
        }

        CHECK(achou_evento);
        mao_liberar(&mao);

        /* Pedir a carta que ele ja ia receber conta como feito, sem trocar nada. */
        ajustes.carta_para_o_jogador = antiga;
        CHECK(iniciar_com_semente(&mao, semente, &ajustes, NULL));
        CHECK(mao.carta_do_jogador == MAO_AJUSTE_APLICADO);
        CHECK(mesma_carta(mao.cartas[TORNEIO_ASSENTO_JOGADOR][0], antiga));
        CHECK(mao.baralho.count == 48 && cartas_distintas(&mao));
        mao_liberar(&mao);

        /* A carta do adversario ja saiu do baralho: a troca falha e nada muda. */
        ajustes.carta_para_o_jogador = referencia.cartas[TORNEIO_ASSENTO_ADVERSARIO][0];
        CHECK(iniciar_com_semente(&mao, semente, &ajustes, NULL));
        CHECK(mao.carta_do_jogador == MAO_AJUSTE_FALHOU);
        CHECK(mesma_carta(mao.cartas[TORNEIO_ASSENTO_JOGADOR][0], antiga));
        CHECK(mao.baralho.count == 48);
        mao_liberar(&mao);

        /* Sem pedido, o resultado fica neutro. */
        CHECK(iniciar_com_semente(&mao, semente, NULL, NULL));
        CHECK(mao.carta_do_jogador == MAO_AJUSTE_NENHUM);
        mao_liberar(&mao);
    }
}

static void test_carta_forcada_entra_como_primeira_da_proxima_rua(void)
{
    for (unsigned semente = 1; semente <= SEMENTES; semente++) {
        Mao referencia = {0};
        Mao mao = {0};
        FilaEventos fila;
        EventoJogo evento;
        PokerCard primeira;
        PokerCard ultima;
        PokerCard original;
        bool achou_evento = false;

        CHECK(iniciar_com_semente(&referencia, semente, NULL, NULL));
        ir_ao_flop(&referencia);
        original = referencia.board[0];
        mao_liberar(&referencia);

        CHECK(iniciar_com_semente(&referencia, semente, NULL, NULL));
        primeira_e_ultima_do_baralho(&referencia, &primeira, &ultima);

        /* A carta do fundo do baralho sobrevive ate o flop: entra como a primeira do board. */
        fila_eventos_iniciar(&fila);
        CHECK(iniciar_com_semente(&mao, semente, NULL, &fila));
        CHECK(mao_forcar_proxima_carta_do_board(&mao, ultima));
        CHECK(mao.carta_forcada_pendente);
        CHECK(!mao_forcar_proxima_carta_do_board(&mao, ultima));
        ir_ao_flop(&mao);
        CHECK(!mao.carta_forcada_pendente);
        CHECK(mao.carta_forcada_resultado == MAO_AJUSTE_APLICADO);
        CHECK(mesma_carta(mao.board[0], ultima));
        CHECK(cartas_distintas(&mao));
        CHECK(!deck_contains(&mao.baralho, ultima));
        CHECK(deck_contains(&mao.baralho, original));
        CHECK(mao.baralho.count == 44);

        while (fila_eventos_retirar(&fila, &evento)) {
            if (evento.tipo == EVENTO_BOARD_REVELADO && evento.board.rua == POKER_FLOP) {
                CHECK(mesma_carta(evento.board.cartas[0], ultima));
                achou_evento = true;
            }
        }

        CHECK(achou_evento);

        /* Depois do flop vale de novo, para o turn; no river nao ha mais rua. */
        CHECK(mao_forcar_proxima_carta_do_board(&mao, original));
        CHECK(mao_agir(&mao, PASSAR) == POKER_OK);
        CHECK(mao_agir(&mao, PASSAR) == POKER_OK);
        CHECK(mao.cartas_no_board == 4 && mao.carta_forcada_resultado == MAO_AJUSTE_APLICADO);
        CHECK(mesma_carta(mao.board[3], original));
        CHECK(cartas_distintas(&mao));
        CHECK(mao_agir(&mao, PASSAR) == POKER_OK);
        CHECK(mao_agir(&mao, PASSAR) == POKER_OK);
        CHECK(mao.cartas_no_board == 5);
        CHECK(!mao_forcar_proxima_carta_do_board(&mao, ultima));
        mao_liberar(&mao);
        mao_liberar(&referencia);

        /* Pedir a carta que já ia sair como a primeira do flop conta como feito. */
        CHECK(iniciar_com_semente(&mao, semente, NULL, NULL));
        CHECK(mao_forcar_proxima_carta_do_board(&mao, original));
        ir_ao_flop(&mao);
        CHECK(mao.carta_forcada_resultado == MAO_AJUSTE_APLICADO);
        CHECK(mesma_carta(mao.board[0], original));
        CHECK(cartas_distintas(&mao));
        CHECK(mao.baralho.count == 44);
        mao_liberar(&mao);

        /* A carta do topo e queimada: o pedido falha e o board sai como seria. */
        CHECK(iniciar_com_semente(&mao, semente, NULL, NULL));
        CHECK(mao_forcar_proxima_carta_do_board(&mao, primeira));
        ir_ao_flop(&mao);
        CHECK(mao.carta_forcada_resultado == MAO_AJUSTE_FALHOU);
        CHECK(!mao.carta_forcada_pendente);
        CHECK(mesma_carta(mao.board[0], original));
        CHECK(cartas_distintas(&mao));
        mao_liberar(&mao);
    }
}

static void test_carta_forcada_recusa_pedidos_invalidos(void)
{
    Mao mao = {0};
    Mao vazia = {0};

    CHECK(!mao_forcar_proxima_carta_do_board(NULL, (PokerCard){5, POKER_HEARTS}));
    CHECK(!mao_forcar_proxima_carta_do_board(&vazia, (PokerCard){5, POKER_HEARTS}));

    CHECK(iniciar_com_semente(&mao, 3, NULL, NULL));
    CHECK(!mao_forcar_proxima_carta_do_board(&mao, (PokerCard){1, POKER_HEARTS}));
    CHECK(!mao_forcar_proxima_carta_do_board(&mao, (PokerCard){15, POKER_HEARTS}));
    CHECK(!mao_forcar_proxima_carta_do_board(&mao, (PokerCard){5, (PokerSuit)4}));
    CHECK(!mao_forcar_proxima_carta_do_board(&mao, (PokerCard){5, (PokerSuit)-1}));
    CHECK(!mao.carta_forcada_pendente);
    CHECK(mao_forcar_proxima_carta_do_board(&mao, (PokerCard){5, POKER_HEARTS}));

    CHECK(mao_agir(&mao, DESISTIR) == POKER_OK);
    CHECK(mao.situacao == MAO_ENCERRADA);
    CHECK(!mao_forcar_proxima_carta_do_board(&mao, (PokerCard){6, POKER_HEARTS}));
    mao_liberar(&mao);
}

/** Leva a mão do começo ao river, sem apostas além dos blinds. */
static void ir_ao_river(Mao *mao)
{
    while (mao->cartas_no_board < MAO_CARTAS_NO_BOARD) {
        PokerLegalActions legais;

        CHECK(mao->situacao == MAO_EM_ANDAMENTO);
        CHECK(poker_legal_actions(&mao->mesa, mao->mesa.actor, &legais) == POKER_OK);
        CHECK(mao_agir(mao, legais.check ? PASSAR : PAGAR) == POKER_OK);
    }
}

static void test_cartas_no_topo_saem_na_ordem_dada(void)
{
    static const PokerCard TOPO[] = {
        {14, POKER_SPADES}, {13, POKER_DIAMONDS}, {11, POKER_SPADES}, {9, POKER_DIAMONDS},
        {3, POKER_DIAMONDS}, {11, POKER_DIAMONDS}, {13, POKER_CLUBS}, {4, POKER_SPADES},
        {6, POKER_HEARTS}, {14, POKER_HEARTS},
        {9, POKER_CLUBS}, {8, POKER_CLUBS}
    };
    const size_t total = sizeof TOPO / sizeof TOPO[0];

    for (unsigned semente = 1; semente <= SEMENTES; semente++) {
        for (int dealer = 0; dealer < 2; dealer++) {
            MaoAjustes ajustes = {
                .reservar_carta = true,
                .carta_reservada = {2, POKER_CLUBS},
                .cartas_no_topo = TOPO,
                .quantidade_no_topo = total
            };
            Torneio torneio;
            Mao mao = {0};

            torneio_iniciar(&torneio);
            torneio.dealer = dealer;
            srand(semente);
            CHECK(mao_iniciar_com_ajustes(&mao, &torneio, NULL, &ajustes));

            /* Uma para cada um, a começar pelo dealer, e mais uma para cada. */
            CHECK(mesma_carta(mao.cartas[dealer][0], TOPO[0]));
            CHECK(mesma_carta(mao.cartas[1 - dealer][0], TOPO[1]));
            CHECK(mesma_carta(mao.cartas[dealer][1], TOPO[2]));
            CHECK(mesma_carta(mao.cartas[1 - dealer][1], TOPO[3]));
            CHECK(mao.baralho.count == 47);

            /* As queimadas (4, 8 e 10) ficam de fora da mesa. */
            ir_ao_river(&mao);
            CHECK(mesma_carta(mao.board[0], TOPO[5]));
            CHECK(mesma_carta(mao.board[1], TOPO[6]));
            CHECK(mesma_carta(mao.board[2], TOPO[7]));
            CHECK(mesma_carta(mao.board[3], TOPO[9]));
            CHECK(mesma_carta(mao.board[4], TOPO[11]));
            CHECK(cartas_distintas(&mao));

            for (size_t i = 0; i < total; i++) {
                CHECK(!deck_contains(&mao.baralho, TOPO[i]));
            }

            mao_liberar(&mao);
        }
    }
}

static void test_poucas_cartas_no_topo_deixam_o_resto_embaralhado(void)
{
    static const PokerCard TOPO[] = {{14, POKER_SPADES}, {13, POKER_DIAMONDS}};
    bool mudou = false;
    PokerCard terceira = {0, POKER_CLUBS};

    for (unsigned semente = 1; semente <= SEMENTES; semente++) {
        MaoAjustes ajustes = {.cartas_no_topo = TOPO, .quantidade_no_topo = 2};
        Mao mao = {0};
        PokerCard carta;

        CHECK(iniciar_com_semente(&mao, semente, &ajustes, NULL));
        CHECK(mesma_carta(mao.cartas[TORNEIO_ASSENTO_JOGADOR][0], TOPO[0]));
        CHECK(mesma_carta(mao.cartas[TORNEIO_ASSENTO_ADVERSARIO][0], TOPO[1]));
        CHECK(cartas_distintas(&mao));

        carta = mao.cartas[TORNEIO_ASSENTO_JOGADOR][1];
        mudou = mudou || (semente > 1 && !mesma_carta(carta, terceira));
        terceira = carta;
        mao_liberar(&mao);
    }

    CHECK(mudou);
}

static void test_cartas_no_topo_recusa_pedidos_invalidos(void)
{
    static const PokerCard REPETIDA[] = {{14, POKER_SPADES}, {14, POKER_SPADES}};
    static const PokerCard INVALIDA[] = {{1, POKER_SPADES}};
    static const PokerCard RESERVADA[] = {{2, POKER_CLUBS}};
    MaoAjustes ajustes = {.cartas_no_topo = REPETIDA, .quantidade_no_topo = 2};
    Mao referencia = {0};
    Mao mao = {0};

    CHECK(!iniciar_com_semente(&mao, 1, &ajustes, NULL));
    CHECK(mao.situacao == MAO_VAZIA && mao.baralho.head == NULL);

    ajustes = (MaoAjustes){.cartas_no_topo = INVALIDA, .quantidade_no_topo = 1};
    CHECK(!iniciar_com_semente(&mao, 1, &ajustes, NULL));
    ajustes = (MaoAjustes){.cartas_no_topo = NULL, .quantidade_no_topo = 1};
    CHECK(!iniciar_com_semente(&mao, 1, &ajustes, NULL));

    /* A carta reservada já saiu do baralho; sem a reserva, ela pode ir para o topo. */
    ajustes = (MaoAjustes){
        .reservar_carta = true,
        .carta_reservada = {2, POKER_CLUBS},
        .cartas_no_topo = RESERVADA,
        .quantidade_no_topo = 1
    };
    CHECK(!iniciar_com_semente(&mao, 1, &ajustes, NULL));
    CHECK(mao.situacao == MAO_VAZIA && mao.baralho.head == NULL);
    ajustes.reservar_carta = false;
    CHECK(iniciar_com_semente(&mao, 1, &ajustes, NULL));
    CHECK(mesma_carta(mao.cartas[TORNEIO_ASSENTO_JOGADOR][0], RESERVADA[0]));
    mao_liberar(&mao);

    /* Com zero cartas, o baralho sai como sairia sem ajuste nenhum. */
    ajustes = (MaoAjustes){.cartas_no_topo = REPETIDA, .quantidade_no_topo = 0};
    CHECK(iniciar_com_semente(&referencia, 5, NULL, NULL));
    CHECK(iniciar_com_semente(&mao, 5, &ajustes, NULL));

    for (int assento = 0; assento < 2; assento++) {
        for (int i = 0; i < 2; i++) {
            CHECK(mesma_carta(mao.cartas[assento][i], referencia.cartas[assento][i]));
        }
    }

    mao_liberar(&mao);
    mao_liberar(&referencia);
}

static void test_torneio_completo_com_acoes_aleatorias(void)
{
    int confrontos_vencidos = 0;
    int falencias = 0;
    int campeoes = 0;
    int segundas_vidas = 0;

    for (int semente = 1; semente <= SEMENTES; semente++) {
        Torneio torneio;
        Mao mao = {0};
        unsigned sorteio = (unsigned)semente * 7919u + 13u;
        int maos = 0;
        bool terminou = false;

        torneio_iniciar(&torneio);
        srand((unsigned)semente);

        while (!terminou) {
            PokerChips antes = torneio.fichas_jogador + torneio.fichas_adversario;
            bool segunda_vida_antes = torneio.segunda_vida_usada;

            CHECK(++maos <= LIMITE_DE_MAOS);
            CHECK(mao_iniciar(&mao, &torneio));
            jogar_mao_aleatoria(&mao, &sorteio);
            CHECK(mao.situacao == MAO_ENCERRADA);
            CHECK(soma_das_fichas(&mao) == antes);
            CHECK(mao_registrar_no_torneio(&mao, &torneio));

            /* As fichas se conservam, a não ser quando o chefe se levanta com a segunda vida. */
            if (torneio.segunda_vida_usada && !segunda_vida_antes) {
                segundas_vidas++;
                CHECK(torneio.situacao == TORNEIO_EM_ANDAMENTO);
                CHECK(torneio.fichas_jogador == antes);
                CHECK(torneio.fichas_adversario == torneio_segunda_vida(torneio.confronto));
                antes += torneio.fichas_adversario;
            }

            CHECK(torneio.fichas_jogador + torneio.fichas_adversario == antes);

            switch (torneio.situacao) {
                case TORNEIO_EM_ANDAMENTO:
                    break;

                case TORNEIO_CONFRONTO_VENCIDO:
                    confrontos_vencidos++;
                    CHECK(torneio_avancar_confronto(&torneio));
                    break;

                case TORNEIO_JOGADOR_FALIDO:
                    falencias++;
                    if (torneio.recuperacoes < 2) {
                        CHECK(torneio_recuperar_jogador(&torneio));
                    } else {
                        terminou = true;
                    }
                    break;

                case TORNEIO_CAMPEAO:
                    campeoes++;
                    CHECK(torneio.segunda_vida_usada);
                    terminou = true;
                    break;
            }
        }
    }

    CHECK(confrontos_vencidos > 0);
    CHECK(falencias > 0);
    CHECK(campeoes > 0);
    CHECK(segundas_vidas >= campeoes);
}

int main(void)
{
    test_iniciar_posta_blinds_e_da_a_vez_ao_dealer();
    test_iniciar_recusa_pedidos_invalidos();
    test_desistencia_no_preflop_e_registro();
    test_registro_so_depois_de_encerrar();
    test_acao_recusada_nao_altera_a_mao();
    test_agir_sem_mao_em_andamento();
    test_mao_ate_o_river_sem_aumentos();
    test_all_in_antes_do_river_completa_o_board();
    test_stack_menor_que_o_blind_resolve_ao_iniciar();
    test_stack_entre_small_e_big_blind_exige_resposta();
    test_liberar_mao_abandonada();
    test_cartas_ordenadas_recusa_pedidos_invalidos();
    test_cartas_ordenadas_com_mao_invalida_nao_vaza();
    test_mao_registra_as_acoes_aplicadas();
    test_mao_avisa_quando_as_acoes_passam_do_limite();
    test_carta_reservada_fica_fora_do_baralho_e_da_mesa();
    test_carta_dada_ao_jogador_troca_a_primeira_carta_dele();
    test_carta_forcada_entra_como_primeira_da_proxima_rua();
    test_carta_forcada_recusa_pedidos_invalidos();
    test_cartas_no_topo_saem_na_ordem_dada();
    test_poucas_cartas_no_topo_deixam_o_resto_embaralhado();
    test_cartas_no_topo_recusa_pedidos_invalidos();
    test_torneio_completo_com_acoes_aleatorias();
    puts("OK: mao completa com baralho, motor e torneio (desistencia, river, all-in em cada rua, stacks curtos, ajustes de carta e torneios inteiros).");
    return EXIT_SUCCESS;
}
