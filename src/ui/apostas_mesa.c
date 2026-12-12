#include "ui/apostas_mesa.h"
#include "ui/animacoes.h"
#include "ui/painel.h"
#include "ui/texto.h"

#include <math.h>
#include <stdio.h>

/* Onde ficam as fichas apostadas: no vão entre o retrato e o board, acima do canto da mão de cada um. */
#define CENTRO_DA_APOSTA_JOGADOR_X 310.0f
#define CENTRO_DA_APOSTA_ADVERSARIO_X 970.0f
#define ETIQUETA_Y 296.0f
#define ETIQUETA_ALTURA 24.0f
#define BASE_DA_PILHA_Y 366.0f
#define VALOR_DA_APOSTA_Y 376.0f

/* Tempos da coleta, em segundos: as fichas esperam um instante na frente de quem apostou e depois seguem. */
#define COLETA_ESPERA 0.45
#define COLETA_VOO 0.5

#define FICHA_RAIO_X 18
#define FICHA_RAIO_Y 7
#define FICHA_ESPESSURA 5
#define FICHAS_POR_PILHA 7
#define PILHAS_POR_APOSTA 3
#define ESPACO_ENTRE_PILHAS 38.0f

typedef enum {
    COLETA_NENHUMA = 0,
    COLETA_PARA_O_CENTRO,
    COLETA_PARA_O_VENCEDOR
} TipoDeColeta;

typedef struct {
    PokerChips valor;
    Color cor;
    Color aro;
} Denominacao;

/* Da maior para a menor. As cores seguem a paleta da mesa: marfim, ouro, preto, vinho e areia. */
static const Denominacao DENOMINACOES[] = {
    { 1000, { 236, 230, 214, 255 }, { 40, 34, 30, 255 } },
    { 500, { 214, 176, 78, 255 }, { 84, 58, 14, 255 } },
    { 100, { 36, 34, 38, 255 }, { 214, 176, 78, 255 } },
    { 50, { 150, 30, 44, 255 }, { 236, 226, 204, 255 } },
    { 10, { 204, 190, 150, 255 }, { 112, 34, 44, 255 } },
    { 1, { 124, 132, 126, 255 }, { 236, 236, 226, 255 } }
};

static PokerChips frente[2];
static PokerChips pequeno_blind;
static PokerChips grande_blind;
static int dealer = -1;
static bool mao_em_curso;

static TipoDeColeta coleta_tipo;
static PokerChips coleta[2];
static int coleta_vencedor;
static double coleta_inicio;
static PokerChips pote_antes_do_pagamento;

static PokerChips soma(const PokerChips valores[2])
{
    return valores[0] + valores[1];
}

static bool coleta_terminou(void)
{
    return GetTime() - coleta_inicio >= COLETA_ESPERA + COLETA_VOO;
}

/** Larga a coleta que já chegou ao destino. */
static void encerrar_coleta_se_terminou(void)
{
    if (coleta_tipo != COLETA_NENHUMA && coleta_terminou()) {
        coleta_tipo = COLETA_NENHUMA;
        coleta[0] = 0;
        coleta[1] = 0;
    }
}

/** Uma ação nova na mesa tira a coleta do caminho: as fichas já chegaram. */
static void encerrar_coleta(void)
{
    coleta_tipo = COLETA_NENHUMA;
    coleta[0] = 0;
    coleta[1] = 0;
}

/** Leva as fichas da frente para o centro ou para o vencedor. Sem fichas na frente, não há o que levar. */
static void iniciar_coleta(TipoDeColeta tipo, int vencedor, PokerChips pote_total)
{
    /* Num all-in, as ruas que faltam e o pagamento chegam no mesmo quadro, sem aposta nova: as
     * fichas que saíram com a primeira seguem para o centro enquanto as cartas abrem. */
    if (soma(frente) <= 0 && animacoes_ativas())
        return;

    encerrar_coleta();

    if (soma(frente) <= 0)
        return;

    coleta[0] = frente[0];
    coleta[1] = frente[1];
    coleta_tipo = tipo;
    coleta_vencedor = vencedor;
    coleta_inicio = GetTime();
    pote_antes_do_pagamento = pote_total > soma(frente) ? pote_total - soma(frente) : 0;
    frente[0] = 0;
    frente[1] = 0;
}

void apostas_mesa_registrar_evento(const EventoJogo *evento)
{
    switch (evento->tipo) {
        case EVENTO_MAO_INICIADA:
            encerrar_coleta();
            dealer = evento->mao_iniciada.dealer;
            pequeno_blind = evento->mao_iniciada.pequeno_blind;
            grande_blind = evento->mao_iniciada.grande_blind;
            frente[0] = evento->mao_iniciada.fichas_postadas[0];
            frente[1] = evento->mao_iniciada.fichas_postadas[1];
            mao_em_curso = true;
            break;

        case EVENTO_ACAO:
            encerrar_coleta();
            if (evento->acao.assento == 0 || evento->acao.assento == 1)
                frente[evento->acao.assento] = evento->acao.total_na_rua;
            break;

        case EVENTO_BOARD_REVELADO:
            /* Num all-in desigual, só a parte que o outro cobriu vai ao pote; o resto já voltou ao dono. */
            if (frente[0] > frente[1])
                frente[0] = frente[1];
            else
                frente[1] = frente[0];
            iniciar_coleta(COLETA_PARA_O_CENTRO, -1, 0);
            break;

        case EVENTO_POTE_PAGO:
            if (evento->pote.vencedores == 1u)
                iniciar_coleta(COLETA_PARA_O_VENCEDOR, 0, evento->pote.pote);
            else if (evento->pote.vencedores == 2u)
                iniciar_coleta(COLETA_PARA_O_VENCEDOR, 1, evento->pote.pote);
            else
                iniciar_coleta(COLETA_PARA_O_CENTRO, -1, 0);
            break;

        case EVENTO_CARTAS_DISTRIBUIDAS:
        case EVENTO_SHOWDOWN:
        case EVENTO_ROLETA:
        case EVENTO_TRAPACA:
        case EVENTO_SEGUNDA_VIDA:
            break;
    }
}

/**
 * Na rodada de apostas, o que está na frente de cada um é o que a mesa diz.
 * Os eventos já deixam isso certo; aqui só se corrige um estado que escapou
 * deles (por exemplo, eventos descartados por uma fila cheia).
 */
static void conferir_com_a_mesa(const Partida *partida)
{
    const PokerTable *mesa = &partida->mao.mesa;

    encerrar_coleta_se_terminou();

    if (coleta_tipo != COLETA_NENHUMA || partida->mao.situacao != MAO_EM_ANDAMENTO ||
        mesa->phase != POKER_ACTING)
        return;

    frente[0] = mesa->player[0].street_bet;
    frente[1] = mesa->player[1].street_bet;
}

PokerChips apostas_mesa_na_frente(void)
{
    encerrar_coleta_se_terminou();
    return soma(frente) + soma(coleta);
}

PokerChips apostas_mesa_pote_do_centro(const Partida *partida)
{
    PokerChips pote;

    conferir_com_a_mesa(partida);

    if (coleta_tipo == COLETA_PARA_O_VENCEDOR)
        return pote_antes_do_pagamento;

    pote = poker_pot(&partida->mao.mesa) - apostas_mesa_na_frente();
    return pote > 0 ? pote : 0;
}

static Color escurecer(Color cor, float fator)
{
    return (Color){ (unsigned char)((float)cor.r * fator), (unsigned char)((float)cor.g * fator),
                    (unsigned char)((float)cor.b * fator), cor.a };
}

/** Uma ficha vista de cima e de lado: o corpo, a face, o aro e o anel de dentro. */
static void desenhar_ficha(float x, float y, Denominacao denominacao, float opacidade)
{
    Color cor = Fade(denominacao.cor, opacidade);
    Color lado = Fade(escurecer(denominacao.cor, 0.55f), opacidade);
    Color aro = Fade(denominacao.aro, opacidade);
    int cx = (int)lroundf(x);
    int cy = (int)lroundf(y);

    DrawEllipse(cx, cy + FICHA_ESPESSURA, FICHA_RAIO_X, FICHA_RAIO_Y, lado);
    DrawRectangle(cx - FICHA_RAIO_X, cy, 2 * FICHA_RAIO_X, FICHA_ESPESSURA, lado);
    DrawEllipse(cx, cy, FICHA_RAIO_X, FICHA_RAIO_Y, cor);
    DrawEllipseLines(cx, cy, FICHA_RAIO_X, FICHA_RAIO_Y, aro);
    DrawEllipseLines(cx, cy, FICHA_RAIO_X * 2 / 3, FICHA_RAIO_Y * 2 / 3, Fade(aro, 0.8f * opacidade));
    DrawRectangle(cx - FICHA_RAIO_X + 1, cy, 4, 1, aro);
    DrawRectangle(cx + FICHA_RAIO_X - 5, cy, 4, 1, aro);
}

/**
 * As fichas de uma aposta, em até PILHAS_POR_APOSTA pilhas das maiores
 * denominações. O desenho dá a ideia do tamanho; o valor exato vem escrito.
 *
 * @param x centro das pilhas.
 * @param base_y onde fica a base da pilha de baixo.
 */
static void desenhar_fichas(float x, float base_y, PokerChips valor, float opacidade)
{
    int quantidades[PILHAS_POR_APOSTA];
    int indices[PILHAS_POR_APOSTA];
    int pilhas = 0;
    PokerChips resto = valor;

    for (size_t d = 0; d < sizeof DENOMINACOES / sizeof DENOMINACOES[0] && pilhas < PILHAS_POR_APOSTA; d++) {
        PokerChips quantas = resto / DENOMINACOES[d].valor;

        resto %= DENOMINACOES[d].valor;
        if (quantas <= 0)
            continue;

        quantidades[pilhas] = quantas > FICHAS_POR_PILHA ? FICHAS_POR_PILHA : (int)quantas;
        indices[pilhas] = (int)d;
        pilhas++;
    }

    for (int p = 0; p < pilhas; p++) {
        float px = x + ((float)p - (float)(pilhas - 1) / 2.0f) * ESPACO_ENTRE_PILHAS;
        float py = base_y - (p % 2 == 1 ? 3.0f : 0.0f);

        for (int k = 0; k < quantidades[p]; k++)
            desenhar_ficha(px, py - (float)(k * FICHA_ESPESSURA), DENOMINACOES[indices[p]], opacidade);
    }
}

/** O valor escrito sob as fichas, em dourado sobre uma plaquinha escura. */
static void desenhar_valor(float x, float y, PokerChips valor, float opacidade)
{
    char texto[32];
    int largura;
    Rectangle placa;

    snprintf(texto, sizeof texto, "%lld", (long long)valor);
    largura = texto_medir_negrito(texto, 18);
    placa = (Rectangle){ x - (float)largura / 2.0f - 9.0f, y, (float)largura + 18.0f, 24.0f };

    DrawRectangleRec(placa, Fade(PAINEL_FUNDO, 0.85f * opacidade));
    DrawRectangleLinesEx(placa, 1.0f, Fade(PAINEL_OURO, 0.8f * opacidade));
    texto_desenhar_negrito(texto, (int)(x - (float)largura / 2.0f), (int)(y + 3.0f), 18,
                           Fade(PAINEL_OURO_VIVO, opacidade));
}

/** Etiqueta com a posição do jogador na mão e o valor do blind; acende na vez dele. */
static void desenhar_etiqueta(int assento, float x, bool na_vez)
{
    char texto[48];
    int largura;
    Rectangle placa;
    bool eh_dealer = assento == dealer;
    float pulso = 0.5f + 0.5f * sinf((float)GetTime() * 3.4f);

    if (eh_dealer)
        snprintf(texto, sizeof texto, "DEALER · SB %lld", (long long)pequeno_blind);
    else
        snprintf(texto, sizeof texto, "BB %lld", (long long)grande_blind);

    largura = texto_medir(texto, 13);
    placa = (Rectangle){ x - ((float)largura + 20.0f) / 2.0f, ETIQUETA_Y, (float)largura + 20.0f, ETIQUETA_ALTURA };

    if (na_vez) {
        DrawRectangleLinesEx((Rectangle){ placa.x - 3.0f, placa.y - 3.0f, placa.width + 6.0f, placa.height + 6.0f },
                             1.0f, Fade(PAINEL_OURO_VIVO, 0.25f + 0.35f * pulso));
    }

    DrawRectangleRec(placa, Fade(PAINEL_FUNDO, 0.9f));
    DrawRectangleLinesEx(placa, na_vez ? 2.0f : 1.0f, na_vez ? PAINEL_OURO_VIVO : Fade(PAINEL_OURO, 0.6f));
    texto_desenhar(texto, (int)(placa.x + 10.0f), (int)(placa.y + 5.0f), 13,
                   na_vez ? PAINEL_OURO_VIVO : PAINEL_TEXTO_SUAVE);
}

/** Moldura dourada que pulsa em volta do contador de fichas de quem tem a vez. */
static void destacar_contador(Rectangle area)
{
    float pulso = 0.5f + 0.5f * sinf((float)GetTime() * 3.4f);

    for (int i = 1; i <= 3; i++) {
        float folga = 2.0f + (float)i * 3.0f;

        DrawRectangleLinesEx((Rectangle){ area.x - folga, area.y - folga, area.width + 2.0f * folga,
                                          area.height + 2.0f * folga },
                             1.5f, Fade(PAINEL_OURO_VIVO, (0.55f - 0.15f * (float)i) * (0.45f + 0.55f * pulso)));
    }
}

static float centro_da_aposta(int assento)
{
    return assento == TORNEIO_ASSENTO_JOGADOR ? CENTRO_DA_APOSTA_JOGADOR_X : CENTRO_DA_APOSTA_ADVERSARIO_X;
}

/** Fichas que esperam na frente e depois seguem para o destino da coleta. */
static void desenhar_coleta(Rectangle contador_jogador, Rectangle contador_adversario, Rectangle pote_do_centro)
{
    double passou = GetTime() - coleta_inicio;
    float voo = (float)((passou - COLETA_ESPERA) / COLETA_VOO);
    float t = painel_suave(voo < 0.0f ? 0.0f : voo);
    Vector2 destino = { pote_do_centro.x + pote_do_centro.width / 2.0f,
                        pote_do_centro.y + pote_do_centro.height / 2.0f };

    if (coleta_tipo == COLETA_PARA_O_VENCEDOR) {
        Rectangle alvo = coleta_vencedor == TORNEIO_ASSENTO_JOGADOR ? contador_jogador : contador_adversario;

        destino = (Vector2){ alvo.x + alvo.width / 2.0f, alvo.y + alvo.height / 2.0f };
    }

    for (int assento = 0; assento < 2; assento++) {
        float x, y, opacidade;

        if (coleta[assento] <= 0)
            continue;

        x = centro_da_aposta(assento);
        y = BASE_DA_PILHA_Y;
        opacidade = 1.0f - (t > 0.7f ? (t - 0.7f) / 0.3f : 0.0f);

        /* Do lugar da aposta até o destino; o valor some assim que as fichas saem. */
        desenhar_fichas(x + (destino.x - x) * t, y + (destino.y - 14.0f - y) * t, coleta[assento], opacidade);

        if (voo <= 0.0f)
            desenhar_valor(x, VALOR_DA_APOSTA_Y, coleta[assento], 1.0f);
        else if (voo < 0.35f)
            desenhar_valor(x, VALOR_DA_APOSTA_Y, coleta[assento], 1.0f - voo / 0.35f);
    }
}

void apostas_mesa_desenhar(const Partida *partida,
                           Rectangle contador_jogador,
                           Rectangle contador_adversario,
                           Rectangle pote_do_centro)
{
    bool em_andamento = partida->mao.situacao == MAO_EM_ANDAMENTO;
    bool vez_do_jogador = em_andamento && partida->situacao == PARTIDA_VEZ_DO_JOGADOR;
    bool vez_do_adversario = em_andamento && partida->situacao == PARTIDA_VEZ_DO_ADVERSARIO;

    conferir_com_a_mesa(partida);

    if (!mao_em_curso || partida->mao.situacao == MAO_VAZIA)
        return;

    desenhar_etiqueta(TORNEIO_ASSENTO_JOGADOR, CENTRO_DA_APOSTA_JOGADOR_X, vez_do_jogador);
    desenhar_etiqueta(TORNEIO_ASSENTO_ADVERSARIO, CENTRO_DA_APOSTA_ADVERSARIO_X, vez_do_adversario);

    if (vez_do_jogador)
        destacar_contador(contador_jogador);
    else if (vez_do_adversario)
        destacar_contador(contador_adversario);

    for (int assento = 0; assento < 2; assento++) {
        if (frente[assento] <= 0)
            continue;

        desenhar_fichas(centro_da_aposta(assento), BASE_DA_PILHA_Y, frente[assento], 1.0f);
        desenhar_valor(centro_da_aposta(assento), VALOR_DA_APOSTA_Y, frente[assento], 1.0f);
    }

    if (coleta_tipo != COLETA_NENHUMA)
        desenhar_coleta(contador_jogador, contador_adversario, pote_do_centro);
}
