#include "ui/seletor_aposta.h"
#include "ui/painel.h"

#define ALTURA_DA_TIRA 32.0f
#define MARGEM_DO_TRILHO 8.0f

/* As frações dos atalhos (1/2, 3/4 e pote), para marcar onde caem na barra. */
static const int NUMERADORES[SELETOR_FRACOES] = { 1, 3, 1 };
static const int DENOMINADORES[SELETOR_FRACOES] = { 2, 4, 1 };

bool seletor_aposta_faixa(const Partida *partida, FaixaDeAposta *faixa)
{
    PokerLegalActions legais;

    if (partida == NULL || partida_acoes_legais(partida, &legais) != POKER_OK)
        return false;

    return faixa_aposta_montar(faixa, &legais, &partida->mao.mesa);
}

SeletorAposta seletor_aposta_posicionar(float direita, float y)
{
    static const float LARGURA_DA_FRACAO[SELETOR_FRACOES] = { 46.0f, 46.0f, 62.0f };
    SeletorAposta seletor;
    float x = direita;

    seletor.valor = (Rectangle){ x - 78.0f, y, 78.0f, ALTURA_DA_TIRA };
    x = seletor.valor.x - 6.0f;
    seletor.mais = (Rectangle){ x - 34.0f, y, 34.0f, ALTURA_DA_TIRA };
    x = seletor.mais.x - 6.0f;
    seletor.trilho = (Rectangle){ x - 200.0f, y, 200.0f, ALTURA_DA_TIRA };
    x = seletor.trilho.x - 6.0f;
    seletor.menos = (Rectangle){ x - 34.0f, y, 34.0f, ALTURA_DA_TIRA };
    x = seletor.menos.x - 14.0f;

    for (int i = SELETOR_FRACOES - 1; i >= 0; i--) {
        seletor.fracoes[i] = (Rectangle){ x - LARGURA_DA_FRACAO[i], y, LARGURA_DA_FRACAO[i], ALTURA_DA_TIRA };
        x = seletor.fracoes[i].x - 6.0f;
    }

    seletor.area = (Rectangle){ seletor.fracoes[0].x, y, direita - seletor.fracoes[0].x, ALTURA_DA_TIRA };
    return seletor;
}

PokerChips seletor_aposta_no_trilho(const SeletorAposta *seletor, const FaixaDeAposta *faixa, float x)
{
    float largura = seletor->trilho.width - 2.0f * MARGEM_DO_TRILHO;

    return faixa_aposta_no_ponto(faixa, (x - seletor->trilho.x - MARGEM_DO_TRILHO) / largura);
}

void seletor_aposta_desenhar_trilho(const SeletorAposta *seletor,
                                    const FaixaDeAposta *faixa,
                                    PokerChips escolhida,
                                    bool arrastando)
{
    Rectangle trilho = seletor->trilho;
    float largura = trilho.width - 2.0f * MARGEM_DO_TRILHO;
    float inicio = trilho.x + MARGEM_DO_TRILHO;
    float fundo = trilho.y + trilho.height / 2.0f - 3.0f;
    float x = inicio + largura * faixa_aposta_posicao(faixa, escolhida);
    Rectangle cursor;

    DrawRectangleRec(trilho, Fade(PAINEL_FUNDO, 0.92f));
    DrawRectangleLinesEx(trilho, 1.0f, Fade(PAINEL_OURO, 0.7f));
    DrawRectangle((int)inicio, (int)fundo, (int)largura, 6, PAINEL_FUNDO_CLARO);
    DrawRectangle((int)inicio, (int)fundo, (int)(x - inicio), 6, PAINEL_VERMELHO_VIVO);

    /* Uma marca onde cada atalho cai, para ver o que meio pote e o pote significam na barra. */
    for (int i = 0; i < SELETOR_FRACOES; i++) {
        PokerChips total = faixa_aposta_fracao_do_pote(faixa, NUMERADORES[i], DENOMINADORES[i]);
        float marca = inicio + largura * faixa_aposta_posicao(faixa, total);

        if (total > faixa->minimo && total < faixa->maximo)
            DrawRectangle((int)marca, (int)(fundo - 4.0f), 1, 14, Fade(PAINEL_OURO, 0.6f));
    }

    cursor = (Rectangle){ x - 6.0f, trilho.y + 4.0f, 12.0f, trilho.height - 8.0f };
    DrawRectangleRec(cursor, arrastando ? PAINEL_OURO_VIVO : PAINEL_OURO);
    DrawRectangleLinesEx(cursor, 1.0f, PAINEL_FUNDO);
}
