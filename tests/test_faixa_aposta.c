#include "gameplay/faixa_aposta.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static FaixaDeAposta faixa(PokerChips minimo, PokerChips maximo, PokerChips pote, PokerChips atual,
                           PokerChips a_pagar)
{
    FaixaDeAposta f = { minimo, maximo, pote, atual, a_pagar, 10 };

    return f;
}

static void test_fracoes_do_pote_numa_aposta_sem_nada_a_pagar(void)
{
    FaixaDeAposta f = faixa(20, 1950, 100, 0, 0);

    CHECK(faixa_aposta_fracao_do_pote(&f, 1, 2) == 50);
    CHECK(faixa_aposta_fracao_do_pote(&f, 3, 4) == 80); /* 75 arredonda ao passo de 10 */
    CHECK(faixa_aposta_fracao_do_pote(&f, 1, 1) == 100);
}

static void test_fracoes_do_pote_depois_de_pagar_o_que_falta(void)
{
    /* Pote de 160 com 60 na mesa: pagar 40 deixa 200, e a fração vale sobre isso. */
    FaixaDeAposta f = faixa(120, 1950, 160, 60, 40);

    CHECK(faixa_aposta_fracao_do_pote(&f, 1, 2) == 160);
    CHECK(faixa_aposta_fracao_do_pote(&f, 3, 4) == 210);
    CHECK(faixa_aposta_fracao_do_pote(&f, 1, 1) == 260);
}

static void test_fracoes_respeitam_o_minimo_e_o_maximo_legais(void)
{
    FaixaDeAposta curta = faixa(100, 1950, 40, 0, 0);
    FaixaDeAposta rasa = faixa(20, 200, 1000, 0, 0);

    /* Meio pote de 40 é 20, mas a aposta mínima é 100. */
    CHECK(faixa_aposta_fracao_do_pote(&curta, 1, 2) == 100);
    /* Pote de 1000 passa do stack: vira o all-in. */
    CHECK(faixa_aposta_fracao_do_pote(&rasa, 1, 1) == 200);
    CHECK(faixa_aposta_fracao_do_pote(&rasa, 1, 2) == 200);
}

static void test_fracao_invalida_cai_no_minimo(void)
{
    FaixaDeAposta f = faixa(40, 1000, 100, 0, 0);

    CHECK(faixa_aposta_fracao_do_pote(&f, 1, 0) == 40);
    CHECK(faixa_aposta_fracao_do_pote(&f, -1, 2) == 40);
    CHECK(faixa_aposta_fracao_do_pote(NULL, 1, 2) == 0);
}

static void test_fracao_enorme_nao_estoura(void)
{
    FaixaDeAposta f = faixa(20, POKER_MAX_STACK, POKER_MAX_STACK, 0, 0);

    CHECK(faixa_aposta_fracao_do_pote(&f, 4, 1) == POKER_MAX_STACK);
}

static void test_pontos_da_barra(void)
{
    FaixaDeAposta f = faixa(20, 1000, 100, 0, 0);

    CHECK(faixa_aposta_no_ponto(&f, 0.0f) == 20);
    CHECK(faixa_aposta_no_ponto(&f, 0.005f) == 20);
    CHECK(faixa_aposta_no_ponto(&f, 1.0f) == 1000);
    CHECK(faixa_aposta_no_ponto(&f, 0.995f) == 1000);
    CHECK(faixa_aposta_no_ponto(&f, 2.0f) == 1000);
    CHECK(faixa_aposta_no_ponto(&f, -1.0f) == 20);
    CHECK(faixa_aposta_no_ponto(&f, 0.5f) == 510);
    CHECK(faixa_aposta_no_ponto(NULL, 0.5f) == 0);
}

static void test_barra_nunca_sai_dos_limites_e_nunca_desce(void)
{
    FaixaDeAposta f = faixa(30, 1990, 250, 70, 50);
    PokerChips anterior = 0;

    for (int i = 0; i <= 1000; i++) {
        PokerChips total = faixa_aposta_no_ponto(&f, (float)i / 1000.0f);

        CHECK(total >= f.minimo && total <= f.maximo);
        CHECK(total >= anterior);
        anterior = total;
    }

    CHECK(anterior == f.maximo);
}

static void test_posicao_na_barra(void)
{
    FaixaDeAposta f = faixa(20, 1020, 100, 0, 0);

    CHECK(faixa_aposta_posicao(&f, 20) == 0.0f);
    CHECK(faixa_aposta_posicao(&f, 1020) == 1.0f);
    CHECK(faixa_aposta_posicao(&f, 520) == 0.5f);
    CHECK(faixa_aposta_posicao(&f, 0) == 0.0f);
    CHECK(faixa_aposta_posicao(&f, 5000) == 1.0f);
    f.maximo = f.minimo;
    CHECK(faixa_aposta_posicao(&f, f.minimo) == 1.0f);
}

static void test_montar_a_partir_das_acoes_legais(void)
{
    PokerTable mesa;
    PokerLegalActions legais;
    PokerChips stacks[2] = { 1000, 1000 };
    FaixaDeAposta f = { 0 };

    CHECK(poker_start_hand(&mesa, stacks, 0, 10, 20) == POKER_OK);
    CHECK(poker_legal_actions(&mesa, mesa.actor, &legais) == POKER_OK);
    CHECK(faixa_aposta_montar(&f, &legais, &mesa));
    CHECK(f.minimo == legais.min_total && f.maximo == legais.max_total);
    CHECK(f.pote == 30 && f.aposta_atual == 20 && f.a_pagar == legais.call_cost);
    CHECK(f.passo == 10);

    /* Sem poder apostar nem aumentar, não há faixa e ela fica como estava. */
    memset(&legais, 0, sizeof legais);
    f.minimo = 7;
    CHECK(!faixa_aposta_montar(&f, &legais, &mesa));
    CHECK(f.minimo == 7);
    CHECK(!faixa_aposta_montar(NULL, &legais, &mesa));
    CHECK(!faixa_aposta_montar(&f, NULL, &mesa));
    CHECK(!faixa_aposta_montar(&f, &legais, NULL));
}

static void test_fracoes_valem_para_o_motor_de_poker(void)
{
    /* Toda aposta que o seletor devolve é aceita pelo motor como aumento legal. */
    for (PokerChips stack = 60; stack <= 3000; stack += 140) {
        PokerTable mesa;
        PokerLegalActions legais;
        PokerChips stacks[2] = { stack, stack + 90 };
        FaixaDeAposta f;

        CHECK(poker_start_hand(&mesa, stacks, 0, 10, 20) == POKER_OK);
        CHECK(poker_legal_actions(&mesa, mesa.actor, &legais) == POKER_OK);

        if (!faixa_aposta_montar(&f, &legais, &mesa))
            continue;

        for (int n = 0; n < 3; n++) {
            static const int NUMERADORES[3] = { 1, 3, 1 };
            static const int DENOMINADORES[3] = { 2, 4, 1 };
            PokerTable copia = mesa;
            PokerChips total = faixa_aposta_fracao_do_pote(&f, NUMERADORES[n], DENOMINADORES[n]);
            PokerAction acao = { POKER_RAISE, total };

            CHECK(total >= f.minimo && total <= f.maximo);
            CHECK(poker_act(&copia, copia.actor, acao) == POKER_OK || total == f.maximo);
        }
    }
}

int main(void)
{
    test_fracoes_do_pote_numa_aposta_sem_nada_a_pagar();
    test_fracoes_do_pote_depois_de_pagar_o_que_falta();
    test_fracoes_respeitam_o_minimo_e_o_maximo_legais();
    test_fracao_invalida_cai_no_minimo();
    test_fracao_enorme_nao_estoura();
    test_pontos_da_barra();
    test_barra_nunca_sai_dos_limites_e_nunca_desce();
    test_posicao_na_barra();
    test_montar_a_partir_das_acoes_legais();
    test_fracoes_valem_para_o_motor_de_poker();
    puts("OK: faixa de aposta (frações do pote, barra, limites legais e acordo com o motor).");
    return EXIT_SUCCESS;
}
