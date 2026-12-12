#include "core/tutorial.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

#define JOGADOR TORNEIO_ASSENTO_JOGADOR
#define ADVERSARIO TORNEIO_ASSENTO_ADVERSARIO

#define VALETE 11
#define REI 13
#define AS 14

/** Os passos, na ordem em que o tutorial os mostra. */
typedef enum {
    PASSO_BEM_VINDO = 0,
    PASSO_FICHAS,
    PASSO_SUAS_CARTAS,
    PASSO_POTE,
    PASSO_IGUALE,
    PASSO_FLOP,
    PASSO_CARTILHA,
    PASSO_APOSTE,
    PASSO_TURN,
    PASSO_TRAPACEIE,
    PASSO_SUSPEITA,
    PASSO_AUMENTE,
    PASSO_RIVER,
    PASSO_ROLETA,
    PASSO_SOBREVIVEU,
    PASSO_FECHE,
    PASSO_GANHOU,
    PASSOS
} Passo;

/** O que um passo precisa lembrar dos anteriores para conferir o texto dele. */
typedef struct {
    PokerChips custo_do_cumplice;
    int chance_do_cumplice;
    PokerChips fichas_antes_do_pote;
} Lembranca;

static const TutorialEntrada NADA = {0};

static PokerHandValue mao_de(const Partida *p, int assento)
{
    PokerHandValue valor = {0};

    CHECK(poker_evaluate_holdem(p->mao.cartas[assento], p->mao.board, p->mao.cartas_no_board, &valor) == POKER_OK);
    return valor;
}

static PokerAction ultima_acao(const Partida *p)
{
    CHECK(p->mao.quantidade_de_acoes > 0);
    return p->mao.acoes[p->mao.quantidade_de_acoes - 1];
}

static PokerLegalActions acoes_legais(const Partida *p)
{
    PokerLegalActions legais;

    CHECK(partida_acoes_legais(p, &legais) == POKER_OK);
    return legais;
}

/** O último evento do cúmplice que está na fila. Esvazia a fila. */
static EventoTrapaca evento_do_cumplice(Partida *p)
{
    EventoTrapaca achado = {0};
    EventoJogo evento;

    while (fila_eventos_retirar(&p->eventos, &evento)) {
        if (evento.tipo == EVENTO_TRAPACA) {
            CHECK(evento.trapaca.pedido == PEDIDO_CUMPLICE);
            achado = evento.trapaca;
        }
    }

    return achado;
}

/** Confere na mesa o que a caixa do passo conta ao jogador. */
static void conferir_o_que_o_texto_diz(const Tutorial *t, Partida *p, Lembranca *lembranca)
{
    const PokerPlayer *jogador = &p->mao.mesa.player[JOGADOR];
    const PokerPlayer *adversario = &p->mao.mesa.player[ADVERSARIO];
    PedidoTrapaca cumplice = {PEDIDO_CUMPLICE, 0, {0, POKER_CLUBS}};

    switch ((Passo)t->passo) {
        case PASSO_BEM_VINDO:
            CHECK(p->situacao == PARTIDA_VEZ_DO_JOGADOR);
            break;

        case PASSO_FICHAS:
            /* "São três, cada um com mais fichas que o anterior." */
            CHECK(TORNEIO_CONFRONTOS == 3);
            CHECK(torneio_fichas_iniciais_adversario(0) < torneio_fichas_iniciais_adversario(1));
            CHECK(torneio_fichas_iniciais_adversario(1) < torneio_fichas_iniciais_adversario(2));
            break;

        case PASSO_SUAS_CARTAS:
            /* "Mais cinco vão abrir na mesa." */
            CHECK(p->mao.cartas_no_board == 0 && MAO_CARTAS_NO_BOARD == 5);
            break;

        case PASSO_POTE:
            CHECK(poker_pot(&p->mao.mesa) == torneio_small_blind(&p->torneio) + torneio_big_blind(&p->torneio));
            CHECK(TORNEIO_FATOR_BLIND > 1);
            break;

        case PASSO_IGUALE:
            CHECK(adversario->street_bet == 2 * jogador->street_bet);
            CHECK(acoes_legais(p).call && acoes_legais(p).to_call > 0);
            break;

        case PASSO_FLOP:
        case PASSO_CARTILHA:
            CHECK(p->mao.cartas_no_board == 3);
            CHECK(mao_de(p, JOGADOR).category == POKER_ONE_PAIR && mao_de(p, JOGADOR).tiebreak[0] == VALETE);
            /* "O valete da mesa faz par com o seu": um em cada lugar. */
            CHECK((p->mao.cartas[JOGADOR][0].rank == VALETE) != (p->mao.cartas[JOGADOR][1].rank == VALETE));
            break;

        case PASSO_APOSTE:
            /* "Ele passou: ninguém apostou nesta rodada." O botão se chama APOSTAR. */
            CHECK(ultima_acao(p).type == POKER_CHECK);
            CHECK(p->mao.mesa.current_bet == 0 && acoes_legais(p).bet);
            break;

        case PASSO_TURN:
            CHECK(p->mao.cartas_no_board == 4 && p->mao.board[3].rank == AS);
            CHECK(mao_de(p, JOGADOR).category == POKER_TWO_PAIR);
            CHECK(ultima_acao(p).type == POKER_BET && adversario->street_bet > 0 && jogador->street_bet == 0);
            break;

        case PASSO_TRAPACEIE:
            CHECK(partida_pode_trapacear(p, cumplice) == POKER_OK);
            lembranca->custo_do_cumplice = partida_custo_da_trapaca(p, PEDIDO_CUMPLICE);
            lembranca->chance_do_cumplice = partida_chance_de_descoberta(p, PEDIDO_CUMPLICE);
            CHECK(lembranca->custo_do_cumplice > 0 && lembranca->chance_do_cumplice > 0);
            (void)evento_do_cumplice(p);
            break;

        case PASSO_SUSPEITA: {
            EventoTrapaca visto = evento_do_cumplice(p);

            CHECK(p->situacao == PARTIDA_VEZ_DO_JOGADOR && visto.resultado == TRAPACA_SUCESSO);
            /* O passo seguinte diz: "O cúmplice contou que ele só tem um par." */
            CHECK(visto.tem_categoria && visto.categoria == POKER_ONE_PAIR);
            CHECK(partida_chance_de_descoberta(p, PEDIDO_CUMPLICE) > lembranca->chance_do_cumplice);
            break;
        }

        case PASSO_AUMENTE:
            /* O botão se chama AUMENTAR, e o jogador ainda iguala a aposta dele. */
            CHECK(p->mao.mesa.current_bet > 0 && acoes_legais(p).raise && acoes_legais(p).to_call > 0);
            CHECK(mao_de(p, JOGADOR).category == POKER_TWO_PAIR);
            CHECK(mao_de(p, ADVERSARIO).category == POKER_ONE_PAIR);
            break;

        case PASSO_RIVER:
            /* "Não mudou nada: você continua na frente." */
            CHECK(p->mao.cartas_no_board == 5);
            CHECK(mao_de(p, JOGADOR).category == POKER_TWO_PAIR);
            CHECK(mao_de(p, ADVERSARIO).category == POKER_ONE_PAIR);
            /* "O preço e o risco do CÚMPLICE subiram desde a primeira vez." */
            CHECK(partida_pode_trapacear(p, cumplice) == POKER_OK);
            CHECK(partida_custo_da_trapaca(p, PEDIDO_CUMPLICE) > lembranca->custo_do_cumplice);
            CHECK(partida_chance_de_descoberta(p, PEDIDO_CUMPLICE) > lembranca->chance_do_cumplice);
            (void)evento_do_cumplice(p);
            break;

        case PASSO_ROLETA:
            CHECK(p->situacao == PARTIDA_ROLETA && p->roleta_motivo == ROLETA_DESCOBERTO);
            CHECK(evento_do_cumplice(p).resultado == TRAPACA_DESCOBERTA);
            CHECK(p->risco.balas_roleta == 1);
            break;

        case PASSO_SOBREVIVEU:
            /* "A suspeita volta ao começo, mas o tambor fica com uma bala a mais." */
            CHECK(p->situacao == PARTIDA_VEZ_DO_JOGADOR);
            CHECK(p->risco.balas_roleta == 2);
            CHECK(partida_chance_de_descoberta(p, PEDIDO_CUMPLICE) == lembranca->chance_do_cumplice);
            break;

        case PASSO_FECHE:
            /* "Sem aposta para igualar, o botão vira PASSAR." */
            CHECK(ultima_acao(p).type == POKER_CHECK);
            CHECK(acoes_legais(p).check && acoes_legais(p).to_call == 0);
            lembranca->fichas_antes_do_pote = jogador->chips;
            break;

        case PASSO_GANHOU: {
            const PokerResult *resultado = &p->mao.resultado;

            CHECK(p->situacao == PARTIDA_MAO_ENCERRADA && resultado->showdown && resultado->winners == 1);
            CHECK(resultado->value[JOGADOR].category == POKER_TWO_PAIR);
            CHECK(resultado->value[JOGADOR].tiebreak[0] == AS && resultado->value[JOGADOR].tiebreak[1] == VALETE);
            CHECK(resultado->value[ADVERSARIO].category == POKER_ONE_PAIR);
            CHECK(resultado->value[ADVERSARIO].tiebreak[0] == REI);
            CHECK(p->torneio.fichas_jogador == lembranca->fichas_antes_do_pote + resultado->pot);
            break;
        }

        case PASSOS:
            CHECK(!"passo que o teste não conhece");
            break;
    }
}

/** O que muda numa partida quando alguma coisa acontece nela. */
typedef struct {
    Tutorial tutorial;
    PartidaSituacao situacao;
    size_t acoes;
    size_t registro;
    size_t eventos;
    PokerChips fichas[2];
    SistemaRisco risco;
    uint64_t estado_do_risco;
} Retrato;

static Retrato fotografar(const Tutorial *t, const Partida *p)
{
    Retrato retrato = {0};

    retrato.tutorial = *t;
    retrato.situacao = p->situacao;
    retrato.acoes = p->mao.quantidade_de_acoes;
    retrato.registro = p->quantidade_no_registro;
    retrato.eventos = fila_eventos_tamanho(&p->eventos);
    retrato.fichas[0] = p->mao.mesa.player[0].chips;
    retrato.fichas[1] = p->mao.mesa.player[1].chips;
    retrato.risco = p->risco;
    retrato.estado_do_risco = p->estado_do_risco;
    return retrato;
}

/** Confere que a partida e o tutorial continuam como na foto. */
static void conferir_que_nada_mudou(const Retrato *antes, const Tutorial *t, const Partida *p)
{
    Retrato agora = fotografar(t, p);

    CHECK(agora.tutorial.passo == antes->tutorial.passo);
    CHECK(agora.tutorial.acoes_do_adversario == antes->tutorial.acoes_do_adversario);
    CHECK(agora.situacao == antes->situacao);
    CHECK(agora.acoes == antes->acoes);
    CHECK(agora.registro == antes->registro);
    CHECK(agora.eventos == antes->eventos);
    CHECK(agora.fichas[0] == antes->fichas[0] && agora.fichas[1] == antes->fichas[1]);
    CHECK(agora.risco.balas_roleta == antes->risco.balas_roleta);
    CHECK(agora.estado_do_risco == antes->estado_do_risco);

    for (int i = 0; i < PROB_TRAPACA_TOTAL; i++) {
        CHECK(agora.risco.usos_trapaca[i] == antes->risco.usos_trapaca[i]);
    }
}

static void conferir_que_ignora(Tutorial *t, Partida *p, TutorialEntrada entrada)
{
    Retrato antes = fotografar(t, p);

    CHECK(!tutorial_fazer(t, p, &entrada));
    conferir_que_nada_mudou(&antes, t, p);
}

/**
 * Tudo o que não cumpre a tarefa do passo não pode mexer em nada. Na vez do
 * adversário, nada cumpre.
 */
static void conferir_entradas_erradas(Tutorial *t, Partida *p)
{
    const TutorialPasso *passo = tutorial_passo(t);
    bool vale = p->situacao != PARTIDA_VEZ_DO_ADVERSARIO;
    TutorialTarefa tarefa = passo->tarefa;
    TutorialEntrada entrada = NADA;

    conferir_que_ignora(t, p, NADA);

    if (!vale || (tarefa != TUTORIAL_LER && tarefa != TUTORIAL_PUXAR_GATILHO)) {
        entrada = NADA;
        entrada.continuar = true;
        conferir_que_ignora(t, p, entrada);
    }

    if (!vale || tarefa != TUTORIAL_VER_CARTILHA) {
        entrada = NADA;
        entrada.fechou_cartilha = true;
        conferir_que_ignora(t, p, entrada);
    }

    for (int comando = COMANDO_DESISTIR; comando <= COMANDO_ALL_IN; comando++) {
        bool cumpre = (comando == COMANDO_PASSAR_OU_PAGAR && tarefa == TUTORIAL_PASSAR_OU_PAGAR) ||
                      (comando == COMANDO_APOSTAR && tarefa == TUTORIAL_APOSTAR);

        if (!vale || !cumpre) {
            entrada = NADA;
            entrada.comando = (ComandoJogador)comando;
            entrada.aposta = partida_ajustar_aposta(p, 0, 0);
            conferir_que_ignora(t, p, entrada);
        }
    }

    for (int tipo = PEDIDO_BEBIDA; tipo < PEDIDO_TOTAL; tipo++) {
        if (!vale || tarefa != TUTORIAL_TRAPACEAR || tipo != (int)passo->trapaca) {
            entrada = NADA;
            entrada.pedido = (PedidoTrapaca){(TipoDePedido)tipo, 0, {7, POKER_HEARTS}};
            conferir_que_ignora(t, p, entrada);
        }
    }

    if (vale && tarefa == TUTORIAL_APOSTAR) {
        PokerChips recusadas[] = {
            0, acoes_legais(p).min_total - 1, passo->aposta_maxima + 1, acoes_legais(p).max_total
        };

        for (size_t i = 0; i < sizeof recusadas / sizeof recusadas[0]; i++) {
            entrada = NADA;
            entrada.comando = COMANDO_APOSTAR;
            entrada.aposta = recusadas[i];
            conferir_que_ignora(t, p, entrada);
        }
    }
}

/** O valor da aposta só se move no passo que pede uma, entre o mínimo e o limite dele. */
static void conferir_ajuste_da_aposta(const Tutorial *t, const Partida *p)
{
    const TutorialPasso *passo = tutorial_passo(t);
    PokerChips minimo = partida_ajustar_aposta(p, 0, 0);

    CHECK(tutorial_ajustar_aposta(t, p, 0, 0) == minimo);

    if (passo->tarefa != TUTORIAL_APOSTAR || p->situacao != PARTIDA_VEZ_DO_JOGADOR) {
        CHECK(tutorial_ajustar_aposta(t, p, minimo, 1) == minimo);
        CHECK(tutorial_ajustar_aposta(t, p, minimo + 500, 0) == minimo);
        return;
    }

    CHECK(minimo > 0 && minimo < passo->aposta_maxima);
    CHECK(tutorial_ajustar_aposta(t, p, minimo, -1) == minimo);
    CHECK(tutorial_ajustar_aposta(t, p, minimo, 1) == minimo + 1);
    CHECK(tutorial_ajustar_aposta(t, p, passo->aposta_maxima, 1) == passo->aposta_maxima);
    CHECK(tutorial_ajustar_aposta(t, p, passo->aposta_maxima, -1) == passo->aposta_maxima - 1);
    CHECK(tutorial_ajustar_aposta(t, p, 1000000, 1000000) == passo->aposta_maxima);
    /* O jogador nunca fica all-in: a mão acabaria antes do roteiro. */
    CHECK(passo->aposta_maxima < acoes_legais(p).max_total);
}

/** A entrada que cumpre a tarefa do passo. */
static TutorialEntrada entrada_certa(const Tutorial *t, const Partida *p, int passos_da_aposta)
{
    const TutorialPasso *passo = tutorial_passo(t);
    TutorialEntrada entrada = NADA;

    switch (passo->tarefa) {
        case TUTORIAL_LER:
        case TUTORIAL_PUXAR_GATILHO:
            entrada.continuar = true;
            break;

        case TUTORIAL_VER_CARTILHA:
            entrada.fechou_cartilha = true;
            break;

        case TUTORIAL_PASSAR_OU_PAGAR:
            entrada.comando = COMANDO_PASSAR_OU_PAGAR;
            break;

        case TUTORIAL_APOSTAR:
            entrada.comando = COMANDO_APOSTAR;
            entrada.aposta = tutorial_ajustar_aposta(t, p, tutorial_ajustar_aposta(t, p, 0, 0), passos_da_aposta);
            break;

        case TUTORIAL_TRAPACEAR:
            entrada.pedido.tipo = passo->trapaca;
            break;
    }

    return entrada;
}

/**
 * Joga o tutorial do começo ao fim, com as apostas subindo tantas fichas acima
 * do mínimo, e confere a mesa em cada passo.
 */
static void jogar_o_tutorial(Tutorial *t, Partida *p, int no_flop, int no_turn)
{
    static PartidaSalva salva;
    Lembranca lembranca = {0};

    CHECK(tutorial_iniciar(t, p));
    CHECK(tutorial_total_de_passos() == PASSOS);

    for (int i = 0; i < PASSOS; i++) {
        TutorialEntrada entrada;
        Retrato antes;

        while (p->situacao == PARTIDA_VEZ_DO_ADVERSARIO) {
            conferir_entradas_erradas(t, p);
            CHECK(tutorial_ajustar_aposta(t, p, 100, 1) == 0);
            CHECK(tutorial_agir_adversario(t, p) == POKER_OK);
        }

        CHECK(t->passo == i);
        CHECK(!partida_exportar(p, &salva));
        conferir_o_que_o_texto_diz(t, p, &lembranca);
        conferir_entradas_erradas(t, p);
        conferir_ajuste_da_aposta(t, p);
        antes = fotografar(t, p);
        CHECK(tutorial_agir_adversario(t, p) != POKER_OK);
        conferir_que_nada_mudou(&antes, t, p);

        entrada = entrada_certa(t, p, i == PASSO_APOSTE ? no_flop : no_turn);
        CHECK(tutorial_fazer(t, p, &entrada));
        CHECK(p->mao.mesa.player[JOGADOR].chips > 0 || p->mao.situacao != MAO_EM_ANDAMENTO);
    }

    CHECK(tutorial_passo(t) == NULL);
    conferir_que_ignora(t, p, (TutorialEntrada){.continuar = true});
    CHECK(tutorial_agir_adversario(t, p) == POKER_ERR_STATE);
}

static void test_o_tutorial_vai_ate_o_fim_com_qualquer_aposta(void)
{
    Tutorial tutorial;
    Partida partida = {0};

    /* Os dois extremos passam do limite de propósito: o ajuste segura a aposta nele. */
    for (int no_flop = 0; no_flop <= 200; no_flop += 20) {
        for (int no_turn = 0; no_turn <= 500; no_turn += 50) {
            jogar_o_tutorial(&tutorial, &partida, no_flop, no_turn);
            partida_encerrar(&partida);
        }
    }
}

static void test_recomecar_no_meio_volta_ao_primeiro_passo(void)
{
    Tutorial tutorial;
    Partida partida = {0};
    PokerCard primeira[2];

    CHECK(tutorial_iniciar(&tutorial, &partida));
    memcpy(primeira, partida.mao.cartas[JOGADOR], sizeof primeira);

    for (int i = 0; i < PASSO_IGUALE; i++) {
        CHECK(tutorial_fazer(&tutorial, &partida, &(TutorialEntrada){.continuar = true}));
    }

    CHECK(tutorial_fazer(&tutorial, &partida, &(TutorialEntrada){.comando = COMANDO_PASSAR_OU_PAGAR}));
    CHECK(tutorial_agir_adversario(&tutorial, &partida) == POKER_OK);

    /* Sem partida_encerrar antes, como quem sai e entra de novo. */
    CHECK(tutorial_iniciar(&tutorial, &partida));
    CHECK(tutorial.passo == 0 && tutorial.acoes_do_adversario == 0);
    CHECK(partida.situacao == PARTIDA_VEZ_DO_JOGADOR && partida.mao.cartas_no_board == 0);

    for (int i = 0; i < 2; i++) {
        CHECK(partida.mao.cartas[JOGADOR][i].rank == primeira[i].rank);
        CHECK(partida.mao.cartas[JOGADOR][i].suit == primeira[i].suit);
    }

    partida_encerrar(&partida);
}

static void test_cada_tarefa_tem_os_textos_de_que_precisa(void)
{
    for (int i = 0; i < tutorial_total_de_passos(); i++) {
        Tutorial tutorial = {i, 0};
        const TutorialPasso *passo = tutorial_passo(&tutorial);
        bool trapacear;

        CHECK(passo != NULL);
        trapacear = passo->tarefa == TUTORIAL_TRAPACEAR;
        CHECK(passo->titulo != NULL && passo->titulo[0] != '\0');
        CHECK(passo->texto != NULL && passo->texto[0] != '\0');
        CHECK((passo->texto_na_tela != NULL) == (trapacear || passo->tarefa == TUTORIAL_VER_CARTILHA));
        CHECK((passo->texto_no_risco != NULL) == trapacear);
        CHECK((passo->trapaca != PEDIDO_NENHUM) == trapacear);
        CHECK((passo->aposta_maxima > 0) == (passo->tarefa == TUTORIAL_APOSTAR));
    }
}

static void test_pedidos_invalidos_nao_derrubam_o_tutorial(void)
{
    Tutorial tutorial = {0};
    Partida partida = {0};
    Tutorial antes_do_primeiro = {-1, 0};
    Tutorial depois_do_ultimo = {0};

    depois_do_ultimo.passo = tutorial_total_de_passos();

    CHECK(!tutorial_iniciar(NULL, &partida));
    CHECK(!tutorial_iniciar(&tutorial, NULL));
    CHECK(tutorial_passo(NULL) == NULL);
    CHECK(tutorial_passo(&antes_do_primeiro) == NULL);
    CHECK(tutorial_passo(&depois_do_ultimo) == NULL);
    CHECK(tutorial_agir_adversario(NULL, &partida) == POKER_ERR_ARGUMENT);
    CHECK(tutorial_agir_adversario(&tutorial, NULL) == POKER_ERR_ARGUMENT);
    CHECK(tutorial_ajustar_aposta(NULL, &partida, 10, 1) == 0);
    CHECK(tutorial_ajustar_aposta(&tutorial, NULL, 10, 1) == 0);
    CHECK(!tutorial_fazer(NULL, &partida, &NADA));
    CHECK(!tutorial_fazer(&tutorial, NULL, &NADA));
    CHECK(!tutorial_fazer(&tutorial, &partida, NULL));

    /* Uma partida que nunca começou não tem vez para o adversário agir. */
    CHECK(tutorial_agir_adversario(&tutorial, &partida) != POKER_OK);
    CHECK(tutorial.acoes_do_adversario == 0);
}

int main(void)
{
    test_o_tutorial_vai_ate_o_fim_com_qualquer_aposta();
    test_recomecar_no_meio_volta_ao_primeiro_passo();
    test_cada_tarefa_tem_os_textos_de_que_precisa();
    test_pedidos_invalidos_nao_derrubam_o_tutorial();

    puts("OK: tutorial jogado do começo ao fim, com o que cada texto diz conferido na mesa.");
    return 0;
}
