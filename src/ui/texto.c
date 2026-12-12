#include "ui/texto.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>

#define CAMINHO_NORMAL "assets/fonts/Lato-Regular.ttf"
#define CAMINHO_NEGRITO "assets/fonts/Lato-Bold.ttf"

/*
 * Medidas de um atlas de 100 px: na fonte padrão da raylib, as maiúsculas vão
 * de 10% a 80% da altura pedida e o x tem 50%; na Lato, as maiúsculas vão de
 * 22% a 82% e o x tem 43%. Com a Lato 7/6 maior, as duas alturas ficam iguais
 * às de antes, e subir o texto 0,157 da altura pedida põe as maiúsculas de
 * novo entre 10% e 80%. Outra fonte precisaria ser medida de novo.
 */
#define AMPLIACAO (7.0f / 6.0f)
#define SUBIDA 0.157f

/* Entre as linhas de um texto com '\n' fica o mesmo espaço da raylib. */
#define ENTRELINHA 2.0f

/* Como em DrawText e MeasureText, um tamanho abaixo de 10 vale 10. */
#define TAMANHO_MINIMO 10

#define ESTILO_NORMAL 0
#define ESTILO_NEGRITO 1
#define ATLAS_MAXIMOS 48

/* ASCII visível e Latin-1, que cobrem o português ("ª" incluída). */
#define PONTOS_TOTAL ((126 - 32 + 1) + (255 - 160 + 1))

/** Um tamanho da fonte já rasterizado, em pixels da janela. */
typedef struct {
    Font fonte;
    int estilo;
    unsigned int ultimo_quadro;
} Atlas;

static unsigned char *dados_da_fonte[2];
static int tamanho_dos_dados[2];
static int pontos[PONTOS_TOTAL];
static Atlas atlas[ATLAS_MAXIMOS];
static int total_de_atlas;
static float escala_da_janela = 1.0f;
static Vector2 canto_do_desenho = { 0.0f, 0.0f };
static unsigned int quadro_atual;

void texto_iniciar(void)
{
    static const char *const CAMINHOS[2] = { CAMINHO_NORMAL, CAMINHO_NEGRITO };
    int total = 0;

    for (int ponto = 32; ponto <= 126; ponto++)
        pontos[total++] = ponto;
    for (int ponto = 160; ponto <= 255; ponto++)
        pontos[total++] = ponto;

    for (int estilo = 0; estilo < 2; estilo++) {
        if (dados_da_fonte[estilo] == NULL)
            dados_da_fonte[estilo] = LoadFileData(CAMINHOS[estilo], &tamanho_dos_dados[estilo]);
    }
}

static void descartar_atlas(void)
{
    for (int i = 0; i < total_de_atlas; i++)
        UnloadFont(atlas[i].fonte);

    total_de_atlas = 0;
}

/** Libera o arquivo lido de um estilo; sem ele, o estilo não é mais usado. */
static void largar_dados(int estilo)
{
    if (dados_da_fonte[estilo] != NULL)
        UnloadFileData(dados_da_fonte[estilo]);

    dados_da_fonte[estilo] = NULL;
    tamanho_dos_dados[estilo] = 0;
}

void texto_encerrar(void)
{
    descartar_atlas();
    largar_dados(ESTILO_NORMAL);
    largar_dados(ESTILO_NEGRITO);

    escala_da_janela = 1.0f;
    canto_do_desenho = (Vector2){ 0.0f, 0.0f };
}

void texto_comecar_quadro(float escala, Vector2 deslocamento)
{
    quadro_atual++;

    if (!(escala > 0.0f))
        escala = 1.0f;

    if (fabsf(escala - escala_da_janela) > 0.0001f) {
        descartar_atlas();
        escala_da_janela = escala;
    }

    canto_do_desenho = deslocamento;
}

/** Indica se a fonte é a padrão da raylib, que LoadFontFromMemory devolve quando não consegue ler o arquivo. */
static bool fonte_padrao(Font fonte)
{
    Font padrao = GetFontDefault();

    return fonte.texture.id == padrao.texture.id && fonte.glyphs == padrao.glyphs;
}

/**
 * Larga uma fonte que não carregou, para cada texto de cada quadro não tentar
 * de novo. Sem o negrito, os títulos saem na fonte normal; sem a fonte normal,
 * todo o texto volta para a fonte padrão da raylib, para não misturar as duas.
 */
static void desistir_da_fonte(int estilo)
{
    largar_dados(estilo);

    if (estilo == ESTILO_NORMAL)
        largar_dados(ESTILO_NEGRITO);
}

/**
 * A vaga do atlas usado há mais tempo, ou -1. Um atlas já usado neste quadro
 * não sai: a textura dele ainda vai ser desenhada no fim do quadro.
 */
static int atlas_mais_antigo(void)
{
    int escolhido = -1;

    for (int i = 0; i < total_de_atlas; i++) {
        if (atlas[i].ultimo_quadro == quadro_atual)
            continue;

        if (escolhido < 0 || atlas[i].ultimo_quadro < atlas[escolhido].ultimo_quadro)
            escolhido = i;
    }

    return escolhido;
}

static Atlas *criar_atlas(int pixels, int estilo)
{
    int vaga = total_de_atlas;
    Font fonte;

    if (vaga == ATLAS_MAXIMOS) {
        vaga = atlas_mais_antigo();

        if (vaga < 0)
            return NULL;
    }

    fonte = LoadFontFromMemory(".ttf", dados_da_fonte[estilo], tamanho_dos_dados[estilo], pixels, pontos,
                               PONTOS_TOTAL);

    if (fonte_padrao(fonte)) {
        desistir_da_fonte(estilo);
        return NULL;
    }

    /* As letras foram lidas, mas a textura não subiu para a placa de vídeo. */
    if (fonte.texture.id == 0) {
        UnloadFont(fonte);
        desistir_da_fonte(estilo);
        return NULL;
    }

    /* A raylib guarda também uma imagem de cada letra, que só serve para escrever numa Image. */
    for (int i = 0; i < fonte.glyphCount; i++) {
        UnloadImage(fonte.glyphs[i].image);
        fonte.glyphs[i].image = (Image){ 0 };
    }

    SetTextureFilter(fonte.texture, TEXTURE_FILTER_BILINEAR);

    if (vaga == total_de_atlas)
        total_de_atlas++;
    else
        UnloadFont(atlas[vaga].fonte);

    atlas[vaga] = (Atlas){ fonte, estilo, quadro_atual };
    return &atlas[vaga];
}

/** O atlas do tamanho pedido na escala da janela, ou NULL para cair na fonte padrão. */
static Atlas *atlas_para(int tamanho, bool negrito)
{
    int estilo = negrito && dados_da_fonte[ESTILO_NEGRITO] != NULL ? ESTILO_NEGRITO : ESTILO_NORMAL;
    int pixels = (int)lroundf((float)tamanho * AMPLIACAO * escala_da_janela);
    Atlas *novo;

    if (dados_da_fonte[estilo] == NULL)
        return NULL;

    /* Numa janela muito pequena, a letra ainda precisa de alguns pixels. */
    if (pixels < 4)
        pixels = 4;

    for (int i = 0; i < total_de_atlas; i++) {
        if (atlas[i].estilo == estilo && atlas[i].fonte.baseSize == pixels) {
            atlas[i].ultimo_quadro = quadro_atual;
            return &atlas[i];
        }
    }

    novo = criar_atlas(pixels, estilo);

    /* Se o negrito acabou de falhar, este texto já sai na fonte normal. */
    if (novo == NULL && estilo == ESTILO_NEGRITO && dados_da_fonte[ESTILO_NEGRITO] == NULL)
        return atlas_para(tamanho, false);

    return novo;
}

/**
 * Quanto a caneta anda depois de uma letra, em pixels da janela. A raylib
 * guarda o avanço truncado em pixels inteiros; o meio pixel devolve, na
 * média, o que o truncamento tira.
 */
static float avanco(const Font *fonte, int ponto)
{
    int glifo = GetGlyphIndex(*fonte, ponto);
    int largura = fonte->glyphs[glifo].advanceX;

    if (largura == 0)
        largura = (int)fonte->recs[glifo].width + fonte->glyphs[glifo].offsetX;

    return (float)largura + 0.5f;
}

static void desenhar(const char *texto, int x, int y, int tamanho, bool negrito, Color cor)
{
    Atlas *escolhido;
    float tamanho_no_desenho;
    float inicio;
    float caneta;
    float linha;

    if (texto == NULL || texto[0] == '\0')
        return;

    if (tamanho < TAMANHO_MINIMO)
        tamanho = TAMANHO_MINIMO;

    escolhido = atlas_para(tamanho, negrito);

    if (escolhido == NULL) {
        DrawText(texto, x, y, tamanho, cor);
        return;
    }

    /* Neste tamanho, um pixel do atlas cobre exatamente um pixel da janela. */
    tamanho_no_desenho = (float)escolhido->fonte.baseSize / escala_da_janela;
    inicio = canto_do_desenho.x + (float)x * escala_da_janela;
    caneta = inicio;
    linha = roundf(canto_do_desenho.y + ((float)y - SUBIDA * (float)tamanho) * escala_da_janela);

    for (int i = 0; texto[i] != '\0';) {
        int bytes = 0;
        int ponto = GetCodepointNext(&texto[i], &bytes);

        i += bytes > 0 ? bytes : 1;

        if (ponto == '\n') {
            caneta = inicio;
            linha += roundf(((float)tamanho + ENTRELINHA) * escala_da_janela);
            continue;
        }

        if (ponto != ' ' && ponto != '\t') {
            /* Cada letra começa num pixel inteiro da janela, para não borrar. */
            Vector2 posicao = { (roundf(caneta) - canto_do_desenho.x) / escala_da_janela,
                                (linha - canto_do_desenho.y) / escala_da_janela };

            DrawTextCodepoint(escolhido->fonte, ponto, posicao, tamanho_no_desenho, cor);
        }

        caneta += avanco(&escolhido->fonte, ponto);
    }
}

static int medir(const char *texto, int tamanho, bool negrito)
{
    Atlas *escolhido;
    float linha = 0.0f;
    float maior = 0.0f;

    if (texto == NULL || texto[0] == '\0')
        return 0;

    if (tamanho < TAMANHO_MINIMO)
        tamanho = TAMANHO_MINIMO;

    escolhido = atlas_para(tamanho, negrito);

    if (escolhido == NULL)
        return MeasureText(texto, tamanho);

    for (int i = 0; texto[i] != '\0';) {
        int bytes = 0;
        int ponto = GetCodepointNext(&texto[i], &bytes);

        i += bytes > 0 ? bytes : 1;

        if (ponto == '\n') {
            if (linha > maior)
                maior = linha;

            linha = 0.0f;
        } else {
            linha += avanco(&escolhido->fonte, ponto);
        }
    }

    if (linha > maior)
        maior = linha;

    return (int)ceilf(maior / escala_da_janela - 0.001f);
}

void texto_desenhar(const char *texto, int x, int y, int tamanho, Color cor)
{
    desenhar(texto, x, y, tamanho, tamanho >= TEXTO_TAMANHO_DOS_TITULOS, cor);
}

int texto_medir(const char *texto, int tamanho)
{
    return medir(texto, tamanho, tamanho >= TEXTO_TAMANHO_DOS_TITULOS);
}

void texto_desenhar_negrito(const char *texto, int x, int y, int tamanho, Color cor)
{
    desenhar(texto, x, y, tamanho, true, cor);
}

int texto_medir_negrito(const char *texto, int tamanho)
{
    return medir(texto, tamanho, true);
}
