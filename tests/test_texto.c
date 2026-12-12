#include "ui/texto.h"
#include "raylib.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

#define TEXTURA_PADRAO 1u
#define LETRAS_MAXIMAS 64

typedef struct {
    int ponto;
    Vector2 posicao;
    float tamanho;
    unsigned int textura;
} Letra;

static const Color BRANCO = { 255, 255, 255, 255 };

/* O que o mock da raylib faz dar errado quando o teste pede. */
static bool falhar_arquivos;
static bool falhar_normal;
static bool falhar_negrito;
static bool falhar_textura;

static const char *arquivos_lidos[4];
static int leituras, arquivos_liberados;
static int cargas, fontes_liberadas, imagens_liberadas, filtros, texturas_vivas;
static int pixels_pedidos, pixels_liberados;
static unsigned char estilo_pedido;
static unsigned int proxima_textura;
static Letra letras[LETRAS_MAXIMAS];
static int total_de_letras;
static int textos_padrao, medidas_padrao;
static int x_padrao, y_padrao, tamanho_padrao;
static GlyphInfo glifo_padrao;
static Rectangle retangulo_padrao;

static void limpar_mock(void)
{
    falhar_arquivos = falhar_normal = falhar_negrito = falhar_textura = false;
    memset(arquivos_lidos, 0, sizeof arquivos_lidos);
    leituras = arquivos_liberados = 0;
    cargas = fontes_liberadas = imagens_liberadas = filtros = texturas_vivas = 0;
    pixels_pedidos = pixels_liberados = 0;
    estilo_pedido = 0;
    proxima_textura = 100;
    total_de_letras = 0;
    textos_padrao = medidas_padrao = 0;
    x_padrao = y_padrao = tamanho_padrao = 0;
}

static bool proximo(float atual, float esperado)
{
    return fabsf(atual - esperado) < 0.001f;
}

/** Indica se um valor do desenho lógico cai num pixel inteiro da janela. */
static bool pixel_inteiro(float logico, float escala, float canto)
{
    float janela = canto + logico * escala;

    return fabsf(janela - roundf(janela)) < 0.001f;
}

/** O avanço que o mock dá a cada letra: o W é largo, a barra não avança e as outras ocupam meio tamanho. */
static int avanco_do_mock(int ponto, int pixels)
{
    if (ponto == 'W')
        return pixels;
    if (ponto == '|')
        return 0;
    return pixels / 2;
}

unsigned char *LoadFileData(const char *caminho, int *tamanho)
{
    unsigned char *dados;

    CHECK(leituras < 4);
    arquivos_lidos[leituras++] = caminho;

    if (falhar_arquivos) {
        *tamanho = 0;
        return NULL;
    }

    dados = malloc(1);
    CHECK(dados != NULL);
    dados[0] = strstr(caminho, "Bold") != NULL ? 'B' : 'N';
    *tamanho = 1;
    return dados;
}

void UnloadFileData(unsigned char *dados)
{
    CHECK(dados != NULL);
    arquivos_liberados++;
    free(dados);
}

Font GetFontDefault(void)
{
    Font padrao = { 10, 1, 0, { TEXTURA_PADRAO, 128, 128, 1, 1 }, &retangulo_padrao, &glifo_padrao };

    return padrao;
}

Font LoadFontFromMemory(const char *tipo, const unsigned char *dados, int tamanho, int pixels, int *pontos,
                        int total_de_pontos)
{
    Font fonte = { 0 };

    CHECK(strcmp(tipo, ".ttf") == 0);
    CHECK(dados != NULL && tamanho == 1);
    CHECK(pontos != NULL && total_de_pontos == 191);
    CHECK(pontos[0] == 32 && pontos[94] == 126 && pontos[95] == 160 && pontos[190] == 255);

    cargas++;
    pixels_pedidos = pixels;
    estilo_pedido = dados[0];

    if ((dados[0] == 'N' && falhar_normal) || (dados[0] == 'B' && falhar_negrito))
        return GetFontDefault();

    fonte.baseSize = pixels;
    fonte.glyphCount = total_de_pontos;
    fonte.glyphPadding = 4;
    fonte.texture.id = falhar_textura ? 0 : proxima_textura++;
    fonte.recs = calloc((size_t)total_de_pontos, sizeof *fonte.recs);
    fonte.glyphs = calloc((size_t)total_de_pontos, sizeof *fonte.glyphs);
    CHECK(fonte.recs != NULL && fonte.glyphs != NULL);

    for (int i = 0; i < total_de_pontos; i++) {
        fonte.glyphs[i].value = pontos[i];
        fonte.glyphs[i].offsetX = 1;
        fonte.glyphs[i].advanceX = avanco_do_mock(pontos[i], pixels);
        fonte.glyphs[i].image.data = malloc(1);
        CHECK(fonte.glyphs[i].image.data != NULL);
        fonte.recs[i].width = (float)(pixels / 2);
    }

    if (fonte.texture.id != 0)
        texturas_vivas++;
    return fonte;
}

void UnloadFont(Font fonte)
{
    /* A fonte padrão é da raylib: o jogo nunca pode liberá-la. */
    CHECK(fonte.texture.id != TEXTURA_PADRAO && fonte.glyphs != &glifo_padrao);
    CHECK(fonte.glyphs != NULL && fonte.recs != NULL);

    for (int i = 0; i < fonte.glyphCount; i++)
        free(fonte.glyphs[i].image.data);

    free(fonte.glyphs);
    free(fonte.recs);
    fontes_liberadas++;
    pixels_liberados = fonte.baseSize;

    if (fonte.texture.id != 0)
        texturas_vivas--;
}

void UnloadImage(Image imagem)
{
    imagens_liberadas++;
    free(imagem.data);
}

void SetTextureFilter(Texture2D textura, int filtro)
{
    CHECK(textura.id != 0 && textura.id != TEXTURA_PADRAO);
    CHECK(filtro == TEXTURE_FILTER_BILINEAR);
    filtros++;
}

int GetGlyphIndex(Font fonte, int ponto)
{
    int reserva = 0;

    for (int i = 0; i < fonte.glyphCount; i++) {
        if (fonte.glyphs[i].value == ponto)
            return i;
        if (fonte.glyphs[i].value == '?')
            reserva = i;
    }

    return reserva;
}

int GetCodepointNext(const char *texto, int *bytes)
{
    const unsigned char *b = (const unsigned char *)texto;

    if (b[0] < 0x80) {
        *bytes = 1;
        return b[0];
    }

    if ((b[0] & 0xE0) == 0xC0 && (b[1] & 0xC0) == 0x80) {
        *bytes = 2;
        return ((b[0] & 0x1F) << 6) | (b[1] & 0x3F);
    }

    *bytes = 1;
    return '?';
}

void DrawTextCodepoint(Font fonte, int ponto, Vector2 posicao, float tamanho, Color cor)
{
    CHECK(cor.a == 255);
    CHECK(total_de_letras < LETRAS_MAXIMAS);
    letras[total_de_letras++] = (Letra){ ponto, posicao, tamanho, fonte.texture.id };
}

void DrawText(const char *texto, int x, int y, int tamanho, Color cor)
{
    CHECK(texto != NULL && cor.a == 255);
    textos_padrao++;
    x_padrao = x;
    y_padrao = y;
    tamanho_padrao = tamanho;
}

int MeasureText(const char *texto, int tamanho)
{
    medidas_padrao++;
    return (int)strlen(texto) * tamanho / 2;
}

static void iniciar_na_escala(float escala, Vector2 canto)
{
    limpar_mock();
    texto_iniciar();
    texto_comecar_quadro(escala, canto);
}

static void test_le_os_dois_arquivos_da_lato(void)
{
    iniciar_na_escala(1.0f, (Vector2){ 0.0f, 0.0f });
    CHECK(leituras == 2);
    CHECK(strcmp(arquivos_lidos[0], "assets/fonts/Lato-Regular.ttf") == 0);
    CHECK(strcmp(arquivos_lidos[1], "assets/fonts/Lato-Bold.ttf") == 0);

    /* Iniciar de novo não lê os arquivos outra vez. */
    texto_iniciar();
    CHECK(leituras == 2);

    texto_encerrar();
    CHECK(arquivos_liberados == 2);
}

static void test_sem_arquivos_usa_a_fonte_padrao(void)
{
    limpar_mock();
    falhar_arquivos = true;
    texto_iniciar();
    texto_comecar_quadro(1.0f, (Vector2){ 0.0f, 0.0f });

    texto_desenhar("Oi", 10, 20, 18, BRANCO);
    CHECK(textos_padrao == 1 && x_padrao == 10 && y_padrao == 20 && tamanho_padrao == 18);
    texto_desenhar_negrito("Oi", 30, 40, 44, BRANCO);
    CHECK(textos_padrao == 2 && x_padrao == 30 && y_padrao == 40 && tamanho_padrao == 44);
    CHECK(texto_medir("Oi", 18) == 18 && texto_medir_negrito("Oi", 44) == 44);
    CHECK(medidas_padrao == 2);
    CHECK(cargas == 0 && total_de_letras == 0);

    texto_encerrar();
    CHECK(arquivos_liberados == 0);
}

static void test_cada_tamanho_vira_um_atlas_so(void)
{
    iniciar_na_escala(1.0f, (Vector2){ 0.0f, 0.0f });

    texto_desenhar("Ab", 10, 20, 20, BRANCO);
    CHECK(cargas == 1 && pixels_pedidos == 23 && estilo_pedido == 'N');
    CHECK(imagens_liberadas == 191 && filtros == 1);

    texto_desenhar("Ab", 10, 60, 20, BRANCO);
    CHECK(texto_medir("Ab", 20) > 0);
    texto_comecar_quadro(1.0f, (Vector2){ 0.0f, 0.0f });
    texto_desenhar("Cd", 0, 0, 20, BRANCO);
    CHECK(cargas == 1);

    texto_desenhar("Ab", 10, 20, 18, BRANCO);
    CHECK(cargas == 2 && pixels_pedidos == 21);
    CHECK(textos_padrao == 0 && medidas_padrao == 0);

    texto_encerrar();
    CHECK(fontes_liberadas == 2 && texturas_vivas == 0 && arquivos_liberados == 2);

    /* Encerrado, o texto volta para a fonte padrão sem tentar carregar nada. */
    texto_desenhar("Ab", 10, 20, 20, BRANCO);
    CHECK(textos_padrao == 1 && cargas == 2);
}

static void test_titulos_e_botoes_em_negrito(void)
{
    iniciar_na_escala(1.0f, (Vector2){ 0.0f, 0.0f });

    texto_desenhar("Titulo", 0, 0, TEXTO_TAMANHO_DOS_TITULOS, BRANCO);
    CHECK(cargas == 1 && estilo_pedido == 'B' && pixels_pedidos == 30);

    texto_desenhar("texto", 0, 0, TEXTO_TAMANHO_DOS_TITULOS - 1, BRANCO);
    CHECK(cargas == 2 && estilo_pedido == 'N' && pixels_pedidos == 29);

    texto_desenhar_negrito("OK", 0, 0, 20, BRANCO);
    CHECK(cargas == 3 && estilo_pedido == 'B' && pixels_pedidos == 23);

    /* O mesmo tamanho na fonte normal é outro atlas. */
    texto_desenhar("OK", 0, 0, 20, BRANCO);
    CHECK(cargas == 4 && estilo_pedido == 'N' && pixels_pedidos == 23);

    CHECK(texto_medir_negrito("OK", 20) == texto_medir("OK", 20));
    CHECK(texto_medir("Titulo", TEXTO_TAMANHO_DOS_TITULOS) > 0);
    CHECK(cargas == 4);

    texto_encerrar();
    CHECK(fontes_liberadas == 4 && texturas_vivas == 0);
}

static void test_posicao_e_largura_na_escala_1(void)
{
    iniciar_na_escala(1.0f, (Vector2){ 0.0f, 0.0f });

    /* Em 23 pixels, o A avança 11 + 0,5 e o W avança 23 + 0,5. */
    texto_desenhar("AW", 10, 20, 20, BRANCO);
    CHECK(total_de_letras == 2);
    CHECK(letras[0].ponto == 'A' && proximo(letras[0].posicao.x, 10.0f));
    CHECK(letras[1].ponto == 'W' && proximo(letras[1].posicao.x, 22.0f));

    /* As maiúsculas sobem 0,157 do tamanho pedido: 20 - 3,14 cai no pixel 17. */
    CHECK(proximo(letras[0].posicao.y, 17.0f) && proximo(letras[1].posicao.y, 17.0f));
    CHECK(proximo(letras[0].tamanho, 23.0f));
    CHECK(letras[0].textura == letras[1].textura && letras[0].textura >= 100);

    CHECK(texto_medir("AW", 20) == 35);
    CHECK(texto_medir("", 20) == 0 && texto_medir(NULL, 20) == 0);

    texto_encerrar();
}

static void test_escala_e_canto_da_janela(void)
{
    const Vector2 canto = { 8.0f, 4.0f };

    iniciar_na_escala(1.0f, (Vector2){ 0.0f, 0.0f });
    texto_desenhar("A", 0, 0, 20, BRANCO);
    CHECK(cargas == 1);

    /* Outra escala refaz os atlas no tamanho em pixels da janela nova. */
    texto_comecar_quadro(1.5f, canto);
    CHECK(fontes_liberadas == 1 && texturas_vivas == 0);

    texto_desenhar("AW", 10, 20, 20, BRANCO);
    CHECK(cargas == 2 && pixels_pedidos == 35);
    CHECK(total_de_letras == 3);

    /* Na janela, o A cai no pixel 8 + 15 = 23 e o W em 23 + 17,5 = 40,5, que vira 41. */
    CHECK(proximo(letras[1].posicao.x, 10.0f));
    CHECK(proximo(letras[2].posicao.x, (41.0f - 8.0f) / 1.5f));
    CHECK(proximo(letras[1].posicao.y, (29.0f - 4.0f) / 1.5f));
    CHECK(proximo(letras[1].tamanho, 35.0f / 1.5f));

    for (int i = 1; i < total_de_letras; i++) {
        CHECK(pixel_inteiro(letras[i].posicao.x, 1.5f, canto.x));
        CHECK(pixel_inteiro(letras[i].posicao.y, 1.5f, canto.y));
    }

    /* (17,5 + 35,5) / 1,5 = 35,3 arredonda para cima. */
    CHECK(texto_medir("AW", 20) == 36);

    /* A mesma escala no quadro seguinte guarda os atlas; uma escala inválida vale como 1. */
    texto_comecar_quadro(1.5f, canto);
    CHECK(fontes_liberadas == 1);
    texto_comecar_quadro(0.0f, (Vector2){ 0.0f, 0.0f });
    CHECK(fontes_liberadas == 2);
    texto_desenhar("A", 0, 0, 20, BRANCO);
    CHECK(pixels_pedidos == 23);

    texto_encerrar();
    CHECK(texturas_vivas == 0);
}

static void test_espacos_quebras_e_acentos(void)
{
    iniciar_na_escala(1.0f, (Vector2){ 0.0f, 0.0f });

    /* O espaço avança sem desenhar; a quebra volta ao começo, 22 pixels abaixo. */
    texto_desenhar("A B\nC", 10, 20, 20, BRANCO);
    CHECK(total_de_letras == 3);
    CHECK(letras[0].ponto == 'A' && letras[1].ponto == 'B' && letras[2].ponto == 'C');
    CHECK(proximo(letras[1].posicao.x, 33.0f));
    CHECK(proximo(letras[2].posicao.x, 10.0f) && proximo(letras[2].posicao.y, 39.0f));
    CHECK(texto_medir("A B\nC", 20) == 35);
    CHECK(texto_medir("C\nA B", 20) == 35);

    /* "Ação" tem quatro letras, duas delas em dois bytes. */
    total_de_letras = 0;
    texto_desenhar("A\xC3\xA7\xC3\xA3o", 0, 0, 20, BRANCO);
    CHECK(total_de_letras == 4);
    CHECK(letras[1].ponto == 0xE7 && letras[2].ponto == 0xE3 && letras[3].ponto == 'o');

    /* Sem avanço guardado, a letra avança a largura dela: 11 + 1 + 0,5. */
    CHECK(texto_medir("||", 20) == 25);

    total_de_letras = 0;
    texto_desenhar("", 0, 0, 20, BRANCO);
    texto_desenhar(NULL, 0, 0, 20, BRANCO);
    CHECK(total_de_letras == 0 && textos_padrao == 0);

    texto_encerrar();
}

static void test_atlas_maximos_e_o_mais_antigo_sai(void)
{
    iniciar_na_escala(1.0f, (Vector2){ 0.0f, 0.0f });

    /* De 10 a 57, cada tamanho dá um número de pixels diferente: 48 atlas. */
    for (int tamanho = 10; tamanho <= 57; tamanho++)
        texto_desenhar_negrito("A", 0, 0, tamanho, BRANCO);
    CHECK(cargas == 48 && texturas_vivas == 48);

    /* Todos foram usados neste quadro: nenhum sai, e o texto novo usa a fonte padrão. */
    texto_desenhar_negrito("A", 0, 0, 58, BRANCO);
    CHECK(cargas == 48 && textos_padrao == 1 && fontes_liberadas == 0);

    /* No quadro seguinte, sai o atlas usado há mais tempo, fora o do tamanho 11, que acabou de ser usado. */
    texto_comecar_quadro(1.0f, (Vector2){ 0.0f, 0.0f });
    texto_desenhar_negrito("A", 0, 0, 11, BRANCO);
    texto_desenhar_negrito("A", 0, 0, 58, BRANCO);
    CHECK(cargas == 49 && fontes_liberadas == 1 && pixels_liberados == 12);
    texto_desenhar_negrito("A", 0, 0, 10, BRANCO);
    CHECK(cargas == 50 && fontes_liberadas == 2 && pixels_liberados == 14);
    CHECK(texturas_vivas == 48 && textos_padrao == 1);

    texto_encerrar();
    CHECK(texturas_vivas == 0);
}

static void test_tamanho_minimo_como_no_drawtext(void)
{
    iniciar_na_escala(1.0f, (Vector2){ 0.0f, 0.0f });

    /* Abaixo de 10, vale 10: 10 x 7/6 dá 12 pixels, e a letra sobe 0,157 de 10. */
    texto_desenhar("A", 0, 20, 8, BRANCO);
    CHECK(cargas == 1 && pixels_pedidos == 12);
    CHECK(proximo(letras[0].posicao.y, 18.0f));
    texto_desenhar("A", 0, 0, 0, BRANCO);
    texto_desenhar("A", 0, 0, 10, BRANCO);
    CHECK(cargas == 1 && textos_padrao == 0);
    CHECK(texto_medir("AA", 1) == texto_medir("AA", 10));

    /* Numa janela muito pequena, o atlas ainda tem 4 pixels. */
    texto_comecar_quadro(0.2f, (Vector2){ 0.0f, 0.0f });
    texto_desenhar("A", 0, 0, 10, BRANCO);
    CHECK(cargas == 2 && pixels_pedidos == 4);

    texto_encerrar();
}

static void test_sem_negrito_os_titulos_saem_na_fonte_normal(void)
{
    limpar_mock();
    falhar_negrito = true;
    texto_iniciar();
    texto_comecar_quadro(1.0f, (Vector2){ 0.0f, 0.0f });

    texto_desenhar("Titulo", 0, 0, 30, BRANCO);
    CHECK(cargas == 2 && estilo_pedido == 'N' && pixels_pedidos == 35);
    CHECK(arquivos_liberados == 1 && textos_padrao == 0 && total_de_letras == 6);

    /* O negrito não é tentado de novo. */
    texto_desenhar("Titulo", 0, 0, 30, BRANCO);
    texto_desenhar_negrito("OK", 0, 0, 20, BRANCO);
    CHECK(cargas == 3 && estilo_pedido == 'N' && pixels_pedidos == 23);

    texto_encerrar();
    CHECK(arquivos_liberados == 2 && texturas_vivas == 0);
}

static void test_sem_a_fonte_normal_tudo_volta_para_a_padrao(void)
{
    limpar_mock();
    falhar_normal = true;
    texto_iniciar();
    texto_comecar_quadro(1.0f, (Vector2){ 0.0f, 0.0f });

    texto_desenhar("Oi", 5, 6, 20, BRANCO);
    CHECK(cargas == 1 && textos_padrao == 1 && x_padrao == 5 && y_padrao == 6);
    CHECK(arquivos_liberados == 2);

    /* Nem a normal nem o negrito são tentados de novo: tudo sai na fonte padrão. */
    texto_desenhar("Oi", 5, 6, 20, BRANCO);
    texto_desenhar_negrito("Oi", 5, 6, 20, BRANCO);
    texto_desenhar("Titulo", 5, 6, 40, BRANCO);
    CHECK(cargas == 1 && textos_padrao == 4);
    CHECK(texto_medir("Oi", 20) == 20 && medidas_padrao == 1);

    texto_encerrar();
    CHECK(arquivos_liberados == 2 && fontes_liberadas == 0);
}

static void test_textura_que_nao_sobe_e_liberada(void)
{
    limpar_mock();
    falhar_textura = true;
    texto_iniciar();
    texto_comecar_quadro(1.0f, (Vector2){ 0.0f, 0.0f });

    texto_desenhar("Oi", 0, 0, 20, BRANCO);
    CHECK(cargas == 1 && fontes_liberadas == 1 && filtros == 0);
    CHECK(arquivos_liberados == 2 && textos_padrao == 1);

    texto_desenhar("Oi", 0, 0, 20, BRANCO);
    CHECK(cargas == 1 && textos_padrao == 2);

    texto_encerrar();
}

int main(void)
{
    test_le_os_dois_arquivos_da_lato();
    test_sem_arquivos_usa_a_fonte_padrao();
    test_cada_tamanho_vira_um_atlas_so();
    test_titulos_e_botoes_em_negrito();
    test_posicao_e_largura_na_escala_1();
    test_escala_e_canto_da_janela();
    test_espacos_quebras_e_acentos();
    test_atlas_maximos_e_o_mais_antigo_sai();
    test_tamanho_minimo_como_no_drawtext();
    test_sem_negrito_os_titulos_saem_na_fonte_normal();
    test_sem_a_fonte_normal_tudo_volta_para_a_padrao();
    test_textura_que_nao_sobe_e_liberada();
    puts("texto: todos os testes passaram");
    return EXIT_SUCCESS;
}
