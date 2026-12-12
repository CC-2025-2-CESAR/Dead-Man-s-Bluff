#include "ui/interface.h"
#include "ui/animacoes.h"
#include "ui/apostas_mesa.h"
#include "ui/cartas.h"
#include "ui/painel.h"
#include "ui/seletor_aposta.h"
#include "ui/texto.h"
#include "core/mao.h"
#include "gameplay/resultado_texto.h"
#include "raylib.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define TITULO_JANELA "Dead Man's Bluff"
#define EVENTOS_NO_REGISTRO 6
#define TAMANHO_LINHA 160

static char registro_de_eventos[EVENTOS_NO_REGISTRO][TAMANHO_LINHA];
static int eventos_registrados;
static Texture2D textura_menu = { 0 };
static Texture2D textura_vitoria = { 0 };
static Texture2D textura_derrota = { 0 };

static Texture2D textura_mesa = { 0 };
static Texture2D textura_protagonista = { 0 };
static Texture2D textura_numeros[10];
static Texture2D textura_confirmacao_novo_jogo = { 0 };
static Texture2D textura_configuracoes = { 0 };
static Texture2D textura_dealer = { 0 };

/* O dealer muda de cara com a suspeita: calmo (dealer.png), desconfiado e
 * bravo. O revólver apontado para o jogador é o bravo armado: é ele quem
 * cobra a trapaça descoberta na roleta russa. dealer_revolver.png foi feita a
 * partir de dealer_bravo.png. */
static Texture2D textura_dealer_desconfiado = { 0 };
static Texture2D textura_dealer_bravo = { 0 };
static Texture2D textura_dealer_revolver = { 0 };

/* As três expressões do oponente do confronto em retratos_do_confronto, por
 * estilo da IA (POKER_AI_CAUTIOUS, BALANCED e AGGRESSIVE). Carregadas só para
 * o confronto em jogo, para não ocupar memória com as nove. */
static Texture2D retratos[3];
static int retratos_do_confronto = -1;

static const Color COR_FUNDO = { 12, 46, 31, 255 };
static const Color COR_OURO = { 212, 175, 55, 255 };
static const Color COR_TEXTO = { 235, 235, 225, 255 };
static const Color COR_TEXTO_SUAVE = { 150, 170, 155, 255 };
static const Color COR_FUNDO_CLARO = { 52, 88, 70, 255 };

static const char *ROTULOS_MENU[MENU_TOTAL] = { "CONTINUAR", "NOVO JOGO", "TUTORIAL", "CONFIGURAÇÕES", "SAIR" };

/** Espaço que a barra de título e a barra de tarefas tiram da altura do monitor. */
#define MARGEM_VERTICAL_DA_JANELA 80

/**
 * Desenha um texto centralizado na largura da tela.
 *
 * @param texto texto a desenhar.
 * @param y posição vertical do topo do texto.
 * @param tamanho altura da fonte em pixels.
 * @param cor cor do texto.
 */
static void desenhar_texto_centralizado(const char *texto, int y, int tamanho, Color cor)
{
    int largura = texto_medir(texto, tamanho);

    texto_desenhar(texto, (LARGURA_TELA - largura) / 2, y, tamanho, cor);
}

/** Ajusta um PNG às dimensões lógicas da tela, preservando sua transparência. */
static void desenhar_textura_tela(Texture2D textura)
{
    if (textura.id == 0)
        return;

    DrawTexturePro(textura,
                   (Rectangle){ 0, 0, (float)textura.width, (float)textura.height },
                   (Rectangle){ 0, 0, (float)LARGURA_TELA, (float)ALTURA_TELA },
                   (Vector2){ 0, 0 }, 0.0f, WHITE);
}

/**
 * Monta a câmera que leva o desenho de LARGURA_TELA por ALTURA_TELA para a
 * janela real: escala igual nos dois eixos e centralizada, deixando faixas
 * nas bordas se a proporção da janela for outra.
 */
static Camera2D camera_da_janela(void)
{
    float largura = (float)GetScreenWidth();
    float altura = (float)GetScreenHeight();
    float escala_x = largura / LARGURA_TELA;
    float escala_y = altura / ALTURA_TELA;
    float escala = escala_x < escala_y ? escala_x : escala_y;
    Camera2D camera = { 0 };

    camera.zoom = escala;
    camera.offset = (Vector2){ (largura - LARGURA_TELA * escala) / 2.0f,
                               (altura - ALTURA_TELA * escala) / 2.0f };
    return camera;
}

#define BOTOES_MAXIMOS 96
#define BOTAO_NENHUM (-1)
#define BOTAO_RESOLUCAO 100
#define BOTAO_VOLTAR_CONFIGURACOES 200
#define BOTAO_SIM 210
#define BOTAO_NAO 211
#define BOTAO_DESISTIR 300
#define BOTAO_PASSAR_OU_PAGAR 301
#define BOTAO_APOSTAR 302
#define BOTAO_ALL_IN 303
#define BOTAO_AUMENTAR 304
#define BOTAO_DIMINUIR 305
#define BOTAO_CONTINUAR 306
#define BOTAO_VOLTAR_DA_MESA 307
#define BOTAO_FRACAO_DO_POTE 312 /* + fração, de 0 a SELETOR_FRACOES - 1 */
#define BOTAO_TRILHO 315

/**
 * Área clicável de uma tela. Cada tela registra os seus botões ao desenhar, e
 * a leitura do mouse no quadro seguinte consulta o que foi registrado. Os
 * valores de id: 0 a MENU_TOTAL - 1 são as opções do menu, BOTAO_RESOLUCAO
 * mais a posição são as resoluções, e os demais estão acima.
 */
typedef struct {
    Rectangle area;
    int id;
} Botao;

static Botao botoes[BOTOES_MAXIMOS];
static int total_de_botoes;
static bool cursor_sobre_botao;
static bool cursor_em_mao;

/** Posição do mouse nas coordenadas de LARGURA_TELA por ALTURA_TELA. */
static Vector2 posicao_do_mouse(void)
{
    return GetScreenToWorld2D(GetMousePosition(), camera_da_janela());
}

static bool mouse_sobre(Rectangle area)
{
    return CheckCollisionPointRec(posicao_do_mouse(), area);
}

/** Registra uma área clicável do quadro e, se o mouse está sobre ela, pede o cursor de mão. */
static void registrar_botao(Rectangle area, int id)
{
    if (total_de_botoes < BOTOES_MAXIMOS)
        botoes[total_de_botoes++] = (Botao){ area, id };

    if (mouse_sobre(area))
        cursor_sobre_botao = true;
}

/** Devolve o id do botão sob o mouse, ou BOTAO_NENHUM. */
static int botao_sob_o_mouse(void)
{
    Vector2 mouse = posicao_do_mouse();

    for (int i = total_de_botoes - 1; i >= 0; i--) {
        if (CheckCollisionPointRec(mouse, botoes[i].area))
            return botoes[i].id;
    }

    return BOTAO_NENHUM;
}

/** Indica se um botão foi registrado no último quadro e continua clicável. */
static bool botao_registrado(int id)
{
    for (int i = 0; i < total_de_botoes; i++) {
        if (botoes[i].id == id)
            return true;
    }

    return false;
}

/** Devolve o id do botão em que o jogador clicou neste quadro, ou BOTAO_NENHUM. */
static int botao_clicado(void)
{
    return IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ? botao_sob_o_mouse() : BOTAO_NENHUM;
}

/** Indica se o mouse mudou de lugar neste quadro. */
static bool mouse_se_moveu(void)
{
    Vector2 delta = GetMouseDelta();

    return delta.x != 0.0f || delta.y != 0.0f;
}

/**
 * Desenha um texto que também é um botão: ele muda de cor e ganha um
 * sublinhado quando o mouse passa por cima.
 *
 * @return a largura do texto, para quem quiser colocar outro ao lado.
 */
static int botao_de_texto(const char *texto, int x, int y, int tamanho, Color cor, int id)
{
    int largura = texto_medir(texto, tamanho);
    Rectangle area = { (float)(x - 8), (float)(y - 4), (float)(largura + 16), (float)(tamanho + 8) };
    bool sobre = mouse_sobre(area);

    texto_desenhar(texto, x, y, tamanho, sobre ? COR_TEXTO : cor);

    if (sobre)
        DrawRectangle(x, y + tamanho + 2, largura, 2, COR_OURO);

    registrar_botao(area, id);
    return largura;
}

/** Como botao_de_texto, centralizado na largura da tela. */
static void botao_centralizado(const char *texto, int y, int tamanho, Color cor, int id)
{
    botao_de_texto(texto, (LARGURA_TELA - texto_medir(texto, tamanho)) / 2, y, tamanho, cor, id);
}

/** Começa um quadro: limpa a janela e passa a desenhar nas coordenadas de LARGURA_TELA por ALTURA_TELA. */
static void comecar_desenho(void)
{
    Camera2D camera = camera_da_janela();

    total_de_botoes = 0;
    cursor_sobre_botao = false;
    texto_comecar_quadro(camera.zoom, camera.offset);

    BeginDrawing();
    ClearBackground(COR_FUNDO);
    BeginMode2D(camera);
}

/** Termina o quadro começado por comecar_desenho e troca o cursor se o mouse entrou ou saiu de um botão. */
static void terminar_desenho(void)
{
    EndMode2D();
    EndDrawing();

    if (cursor_sobre_botao != cursor_em_mao) {
        SetMouseCursor(cursor_sobre_botao ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);
        cursor_em_mao = cursor_sobre_botao;
    }
}

void interface_iniciar(void)
{
    InitWindow(LARGURA_TELA, ALTURA_TELA, TITULO_JANELA);
    texto_iniciar();
    textura_menu = LoadTexture("assets/images/menu.png");
    textura_vitoria = LoadTexture("assets/images/vitoria.png");
    textura_derrota = LoadTexture("assets/images/derrota.png");
    textura_mesa = LoadTexture("assets/images/mesa.png");
    textura_protagonista = LoadTexture("assets/images/protagonista.png");
    for (int i = 0; i < 10; i++)
        textura_numeros[i] = LoadTexture(TextFormat("assets/images/numeros/N%d.png", i));
    textura_confirmacao_novo_jogo = LoadTexture("assets/images/confirmacao_novo_jogo.png");
    textura_configuracoes = LoadTexture("assets/images/configuracoes.png");
    textura_dealer = LoadTexture("assets/images/dealer.png");
    textura_dealer_desconfiado = LoadTexture("assets/images/dealer_desconfiado.png");
    textura_dealer_bravo = LoadTexture("assets/images/dealer_bravo.png");
    textura_dealer_revolver = LoadTexture("assets/images/dealer_revolver.png");
    cartas_iniciar();
    animacoes_iniciar();
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);
}

void interface_encerrar(void)
{
    if (textura_menu.id != 0)
        UnloadTexture(textura_menu);

    if (textura_vitoria.id != 0)
        UnloadTexture(textura_vitoria);

    if (textura_derrota.id != 0)
        UnloadTexture(textura_derrota);

    if (textura_mesa.id != 0)
        UnloadTexture(textura_mesa);

    if (textura_protagonista.id != 0)
        UnloadTexture(textura_protagonista);

    for (int i = 0; i < 10; i++) {
        if (textura_numeros[i].id != 0)
            UnloadTexture(textura_numeros[i]);
    }

    if (textura_confirmacao_novo_jogo.id != 0)
        UnloadTexture(textura_confirmacao_novo_jogo);

    if (textura_configuracoes.id != 0)
        UnloadTexture(textura_configuracoes);

    if (textura_dealer.id != 0)
        UnloadTexture(textura_dealer);

    if (textura_dealer_desconfiado.id != 0)
        UnloadTexture(textura_dealer_desconfiado);

    if (textura_dealer_bravo.id != 0)
        UnloadTexture(textura_dealer_bravo);

    if (textura_dealer_revolver.id != 0)
        UnloadTexture(textura_dealer_revolver);

    for (int i = 0; i < 3; i++) {
        if (retratos[i].id != 0)
            UnloadTexture(retratos[i]);
        retratos[i] = (Texture2D){ 0 };
    }
    retratos_do_confronto = -1;

    cartas_encerrar();
    animacoes_encerrar();
    texto_encerrar();

    CloseWindow();
}

bool interface_fechar_solicitado(void)
{
    return WindowShouldClose();
}

/** Anda uma posição no menu, pulando Continuar quando não há jogo salvo. */
static OpcaoMenu mover_no_menu(OpcaoMenu atual, int sentido, bool continuar_disponivel)
{
    int destino = ((int)atual + sentido + MENU_TOTAL) % MENU_TOTAL;

    if (destino == MENU_CONTINUAR && !continuar_disponivel)
        destino = (destino + sentido + MENU_TOTAL) % MENU_TOTAL;

    return (OpcaoMenu)destino;
}

bool interface_menu_atualizar(OpcaoMenu *selecionada, bool continuar_disponivel)
{
    if (*selecionada == MENU_CONTINUAR && !continuar_disponivel)
        *selecionada = MENU_NOVO_JOGO;

    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
        *selecionada = mover_no_menu(*selecionada, 1, continuar_disponivel);

    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
        *selecionada = mover_no_menu(*selecionada, -1, continuar_disponivel);

    int apontada = botao_sob_o_mouse();
    int clicada = botao_clicado();
    bool clicou = clicada >= 0 && clicada < MENU_TOTAL;

    if (mouse_se_moveu() && apontada >= 0 && apontada < MENU_TOTAL)
        *selecionada = (OpcaoMenu)apontada;

    if (clicou)
        *selecionada = (OpcaoMenu)clicada;

    return clicou || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE);
}

void interface_menu_desenhar(OpcaoMenu selecionada, bool continuar_disponivel, const char *aviso)
{
    comecar_desenho();

    if (textura_menu.id != 0) {
        DrawTexturePro(
            textura_menu,
            (Rectangle){ 0, 0, (float)textura_menu.width, (float)textura_menu.height },
            (Rectangle){ 0, 0, (float)LARGURA_TELA, (float)ALTURA_TELA },
            (Vector2){ 0, 0 },
            0.0f,
            WHITE
        );
    }

    for (int i = 0; i < MENU_TOTAL; i++) {
        int y = 322 + i * 56;
        bool apagada = i == MENU_CONTINUAR && !continuar_disponivel;
        int largura = texto_medir(ROTULOS_MENU[i], 44);

        if (i == (int)selecionada && !apagada)
            desenhar_texto_centralizado(TextFormat("> %s <", ROTULOS_MENU[i]), y, 44, COR_OURO);
        else
            desenhar_texto_centralizado(ROTULOS_MENU[i], y, 44, apagada ? COR_FUNDO_CLARO : COR_TEXTO_SUAVE);

        if (!apagada)
            registrar_botao((Rectangle){ (float)((LARGURA_TELA - largura) / 2 - 40), (float)(y - 6),
                                         (float)(largura + 80), 54.0f }, i);
    }

    if (aviso != NULL)
        desenhar_texto_centralizado(aviso, 612, 24, COR_OURO);

    desenhar_texto_centralizado("Clique ou use W/S e ENTER para escolher", ALTURA_TELA - 60, 20, COR_TEXTO_SUAVE);

    terminar_desenho();
}

RespostaConfirmacao interface_confirmacao_ler_resposta(void)
{
    int clicada = botao_clicado();

    if (IsKeyPressed(KEY_ESCAPE) || clicada == BOTAO_NAO)
        return RESPOSTA_NAO;

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || clicada == BOTAO_SIM)
        return RESPOSTA_SIM;

    return RESPOSTA_NENHUMA;
}

void interface_confirmacao_desenhar(const char *pergunta, const char *detalhe)
{
    comecar_desenho();

    if (textura_confirmacao_novo_jogo.id != 0) {
        desenhar_textura_tela(textura_confirmacao_novo_jogo);
    } else {
        desenhar_texto_centralizado(pergunta, 240, 56, COR_OURO);
        DrawRectangle((LARGURA_TELA - 320) / 2, 320, 320, 3, COR_OURO);
        desenhar_texto_centralizado(detalhe, 360, 28, COR_TEXTO);
        desenhar_texto_centralizado("Clique, ou ENTER para sim e ESC para não",
                                    ALTURA_TELA - 60, 20, COR_TEXTO_SUAVE);
    }

    botao_de_texto("SIM", LARGURA_TELA / 2 - 150 - texto_medir("SIM", 44) / 2, 450, 44, COR_OURO, BOTAO_SIM);
    botao_de_texto("NÃO", LARGURA_TELA / 2 + 150 - texto_medir("NÃO", 44) / 2, 450, 44, COR_TEXTO_SUAVE, BOTAO_NAO);

    terminar_desenho();
}

#define BOTAO_VOLUME 120

static int volume_arrastado = -1;

/** Barra de volume no espaço livre à esquerda da lista de resoluções. */
static Rectangle area_do_volume(int canal)
{
    return (Rectangle){ 50.0f, 323.0f + canal * 84.0f, 160.0f, 8.0f };
}

static bool tecla_de_volume(int tecla)
{
    return IsKeyPressed(tecla) || IsKeyPressedRepeat(tecla);
}

EntradaConfiguracoes interface_configuracoes_ler_entrada(int selecionada)
{
    EntradaConfiguracoes entrada = {0, false, false, -1, -1, -1, 0};
    int apontada = botao_sob_o_mouse();
    int clicada = botao_clicado();
    int total = RESOLUCOES_TOTAL + VOLUMES_TOTAL;
    int foco;

    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
        entrada.movimento = 1;
    } else if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
        entrada.movimento = -1;
    }

    entrada.confirmar = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE);
    entrada.voltar = IsKeyPressed(KEY_ESCAPE);

    if (mouse_se_moveu() && apontada >= BOTAO_RESOLUCAO && apontada < BOTAO_RESOLUCAO + RESOLUCOES_TOTAL)
        entrada.apontada = apontada - BOTAO_RESOLUCAO;
    else if (mouse_se_moveu() && apontada >= BOTAO_VOLUME && apontada < BOTAO_VOLUME + VOLUMES_TOTAL)
        entrada.apontada = RESOLUCOES_TOTAL + apontada - BOTAO_VOLUME;

    if (clicada >= BOTAO_RESOLUCAO && clicada < BOTAO_RESOLUCAO + RESOLUCOES_TOTAL) {
        entrada.apontada = clicada - BOTAO_RESOLUCAO;
        entrada.confirmar = true;
    } else if (clicada == BOTAO_VOLTAR_CONFIGURACOES) {
        entrada.voltar = true;
    } else if (clicada >= BOTAO_VOLUME && clicada < BOTAO_VOLUME + VOLUMES_TOTAL) {
        volume_arrastado = clicada - BOTAO_VOLUME;
    }

    if (entrada.voltar || !IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        volume_arrastado = -1;
    }
    if (volume_arrastado >= 0) {
        Rectangle barra = area_do_volume(volume_arrastado);
        float proporcao = (posicao_do_mouse().x - barra.x) / barra.width;

        if (proporcao < 0.0f) proporcao = 0.0f;
        if (proporcao > 1.0f) proporcao = 1.0f;
        entrada.apontada = RESOLUCOES_TOTAL + volume_arrastado;
        entrada.canal_volume = volume_arrastado;
        entrada.volume = (int)(proporcao * 100.0f + 0.5f);
        entrada.movimento = 0;
        entrada.ajuste_volume = 0;
        entrada.confirmar = false;
    }

    foco = entrada.apontada >= 0 ? entrada.apontada : selecionada;
    foco = (foco + entrada.movimento + total) % total;
    if (foco >= RESOLUCOES_TOTAL) {
        entrada.confirmar = false;
        if (volume_arrastado < 0) {
            if (tecla_de_volume(KEY_LEFT) || tecla_de_volume(KEY_MINUS) || tecla_de_volume(KEY_KP_SUBTRACT)) {
                entrada.ajuste_volume = -5;
            } else if (tecla_de_volume(KEY_RIGHT) || tecla_de_volume(KEY_EQUAL) || tecla_de_volume(KEY_KP_ADD)) {
                entrada.ajuste_volume = 5;
            }
            if (entrada.ajuste_volume != 0)
                entrada.canal_volume = foco - RESOLUCOES_TOTAL;
        }
    }

    return entrada;
}

/** Escreve o nome de uma resolução, como "1280 x 720" ou "TELA CHEIA". */
static void rotulo_da_resolucao(Resolucao resolucao, char *saida, size_t tamanho)
{
    if (resolucao.tela_cheia) {
        snprintf(saida, tamanho, "TELA CHEIA");
    } else {
        snprintf(saida, tamanho, "%d x %d", resolucao.largura, resolucao.altura);
    }
}

static void desenhar_volumes(const Configuracoes *configuracoes, int selecionada)
{
    static const char *rotulos[VOLUMES_TOTAL] = { "GERAL", "SFX", "MÚSICA" };

    texto_desenhar("SOM", 50, 250, 28, COR_OURO);
    for (int canal = 0; canal < VOLUMES_TOTAL; canal++) {
        Rectangle barra = area_do_volume(canal);
        int volume = configuracoes_volume(configuracoes, (CanalVolume)canal);
        bool destacada = selecionada == RESOLUCOES_TOTAL + canal;
        Color cor = destacada ? COR_OURO : COR_TEXTO;
        float preenchido = barra.width * volume / 100.0f;
        const char *valor = TextFormat("%d", volume);

        texto_desenhar(rotulos[canal], (int)barra.x, (int)barra.y - 31, 22, cor);
        texto_desenhar(valor, (int)(barra.x + barra.width) - texto_medir(valor, 22),
                       (int)barra.y - 31, 22, cor);
        DrawRectangleRec(barra, COR_FUNDO_CLARO);
        DrawRectangleRec((Rectangle){barra.x, barra.y, preenchido, barra.height}, COR_OURO);
        DrawCircleV((Vector2){barra.x + preenchido, barra.y + barra.height / 2.0f},
                    destacada ? 9.0f : 7.0f, cor);
        texto_desenhar("0", (int)barra.x, (int)barra.y + 15, 16, COR_TEXTO_SUAVE);
        texto_desenhar("100", (int)(barra.x + barra.width) - texto_medir("100", 16),
                       (int)barra.y + 15, 16, COR_TEXTO_SUAVE);
        registrar_botao((Rectangle){barra.x - 10.0f, barra.y - 35.0f,
                                     barra.width + 20.0f, 64.0f}, BOTAO_VOLUME + canal);
    }
    texto_desenhar("Arraste ou use <- / -> e +/-", 50, 544, 16, COR_TEXTO_SUAVE);
}

void interface_configuracoes_desenhar(const Configuracoes *configuracoes, int selecionada)
{
    comecar_desenho();

    if (textura_configuracoes.id != 0) {
        desenhar_textura_tela(textura_configuracoes);
    } else {
        desenhar_texto_centralizado("CONFIGURAÇÕES", 90, 64, COR_OURO);
        DrawRectangle((LARGURA_TELA - 320) / 2, 175, 320, 3, COR_OURO);
        desenhar_texto_centralizado("RESOLUÇÃO", 215, 32, COR_TEXTO);
        desenhar_texto_centralizado("Clique em uma opção para aplicar, ou use W/S, ENTER e ESC",
                                    ALTURA_TELA - 60, 20, COR_TEXTO_SUAVE);
    }

    for (int i = 0; i < RESOLUCOES_TOTAL; i++) {
        Resolucao resolucao = configuracoes_resolucao(i);
        bool cabe = interface_resolucao_cabe(resolucao);
        bool atual = configuracoes != NULL && i == configuracoes->resolucao;
        char rotulo[32];
        char linha[96];
        int y = textura_configuracoes.id != 0 ? 270 + i * 54 : 290 + i * 56;

        rotulo_da_resolucao(resolucao, rotulo, sizeof rotulo);
        snprintf(linha, sizeof linha, "%s%s%s", rotulo,
                 atual ? "  (atual)" : "",
                 cabe ? "" : "  (não cabe no monitor)");

        if (i == selecionada) {
            desenhar_texto_centralizado(TextFormat("> %s <", linha), y, 36,
                                        cabe ? COR_OURO : COR_TEXTO_SUAVE);
        } else {
            desenhar_texto_centralizado(linha, y, 36, cabe ? COR_TEXTO : COR_TEXTO_SUAVE);
        }

        registrar_botao((Rectangle){ (float)((LARGURA_TELA - texto_medir(linha, 36)) / 2 - 40), (float)(y - 6),
                                     (float)(texto_medir(linha, 36) + 80), 48.0f }, BOTAO_RESOLUCAO + i);
    }

    botao_centralizado("VOLTAR", textura_configuracoes.id != 0 ? 555 : 585,
                       30, COR_TEXTO_SUAVE, BOTAO_VOLTAR_CONFIGURACOES);

    desenhar_volumes(configuracoes, selecionada);

    terminar_desenho();
}

bool interface_resolucao_cabe(Resolucao resolucao)
{
    int monitor;

    if (resolucao.tela_cheia) {
        return true;
    }

    monitor = GetCurrentMonitor();
    return resolucao.largura <= GetMonitorWidth(monitor) &&
           resolucao.altura + MARGEM_VERTICAL_DA_JANELA <= GetMonitorHeight(monitor);
}

/** Põe a janela no meio do monitor onde ela está. */
static void centralizar_janela(Resolucao resolucao)
{
    int monitor = GetCurrentMonitor();
    Vector2 origem = GetMonitorPosition(monitor);
    int x = (int)origem.x + (GetMonitorWidth(monitor) - resolucao.largura) / 2;
    int y = (int)origem.y + (GetMonitorHeight(monitor) - resolucao.altura) / 2;

    SetWindowPosition(x, y);
}

bool interface_aplicar_resolucao(Resolucao resolucao)
{
    bool em_tela_cheia = IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);

    if (!interface_resolucao_cabe(resolucao)) {
        return false;
    }

    if (resolucao.tela_cheia) {
        if (!em_tela_cheia) {
            ToggleBorderlessWindowed();
        }
        return true;
    }

    if (em_tela_cheia) {
        ToggleBorderlessWindowed();
    }

    SetWindowSize(resolucao.largura, resolucao.altura);
    centralizar_janela(resolucao);
    return true;
}

double interface_tempo_do_quadro(void)
{
    return (double)GetFrameTime();
}

#define BOTAO_TRAPACAS 308
#define BOTAO_TRAPACA 400            /* + grupo, de 0 a GRUPOS_DE_TRAPACA - 1 */
#define BOTAO_USAR 410
#define BOTAO_OPCAO_DO_SUBORNO 411   /* + opção, de 0 a 2 */
#define BOTAO_CARTA_DA_MAO 420       /* + carta, 0 ou 1 */
#define BOTAO_VOLTAR_DAS_TRAPACAS 435
#define BOTAO_GRADE 440              /* + posição da carta na grade, de 0 a 51 */
#define BOTAO_CONTINUAR_TRAPACA 500
#define BOTAO_RECUAR 501
#define BOTAO_FECHAR_AVISO 510
#define BOTAO_CARTILHA 309
#define BOTAO_MAO_DA_CARTILHA 520     /* + linha, de 0 a MAOS_NA_CARTILHA - 1 */
#define BOTAO_FECHAR_CARTILHA 530

/* A cartilha mostra as nove categorias de poker.h, da mais forte (linha 0,
 * POKER_STRAIGHT_FLUSH) para a mais fraca (linha 8, POKER_HIGH_CARD). */
#define MAOS_NA_CARTILHA 9

static bool cartilha_aberta;
static bool cartilha_disponivel;
static int mao_destacada;
static double inicio_da_cartilha;
static int mao_no_detalhe = -1;
static double inicio_da_mao_no_detalhe;
static float brilho_das_maos[MAOS_NA_CARTILHA];

/* A categoria da mão que o jogador tem agora, vista no último desenho da mesa. */
static bool jogador_tem_mao;
static PokerCategory categoria_do_jogador_vista;
/* Aberta enquanto uma carta ainda é dada ou virada, a cartilha vai para a linha da mão
 * do jogador quando a carta acaba de virar, se ele ainda não escolheu outra. */
static bool cartilha_segue_a_mao;

/* Os dois painéis da cartilha; um clique fora deles a fecha. */
static const Rectangle CARTILHA_LISTA = { 32.0f, 40.0f, 560.0f, 640.0f };
static const Rectangle CARTILHA_DETALHE = { 612.0f, 40.0f, 636.0f, 640.0f };

/** As cinco trapaças do menu, na ordem em que aparecem. O suborno se abre em três serviços. */
typedef enum {
    GRUPO_BEBIDA = 0,
    GRUPO_CUMPLICE,
    GRUPO_MANGA,
    GRUPO_SUBORNO,
    GRUPO_MARCAR,
    GRUPOS_DE_TRAPACA
} GrupoDeTrapaca;

static const TipoDePedido PEDIDO_DO_GRUPO[GRUPOS_DE_TRAPACA] = {
    PEDIDO_BEBIDA, PEDIDO_CUMPLICE, PEDIDO_MANGA, PEDIDO_SUBORNO_MESA, PEDIDO_MARCAR_CARTA
};

static const TipoDePedido SERVICOS_DO_SUBORNO[3] = {
    PEDIDO_SUBORNO_MESA, PEDIDO_SUBORNO_MAO, PEDIDO_SUBORNO_VER
};

/**
 * Telas das trapaças, que aparecem por cima da mesa na vez do jogador:
 * a lista com o detalhe da escolhida, os serviços do suborno, a carta da mão
 * (marcar ou manga), a grade com as 52 cartas (suborno de carta) e, antes de
 * qualquer trapaça, a tela de risco com CONTINUAR e RECUAR.
 */
typedef enum {
    TRAPACAS_FECHADAS = 0,
    TRAPACAS_MENU,
    TRAPACAS_SUBORNO,
    TRAPACAS_CARTA_DA_MAO,
    TRAPACAS_ESCOLHER_CARTA,
    TRAPACAS_RISCO
} TelaDeTrapacas;

/** O que aparece por cima da mesa depois de uma trapaça ou da roleta, até o jogador fechar. */
typedef enum {
    AVISO_NENHUM = 0,
    AVISO_CUMPLICE,
    AVISO_CARTAS_VISTAS,
    AVISO_BEBIDA,
    AVISO_DESCOBERTO,
    AVISO_ROLETA
} TipoDeAviso;

static TelaDeTrapacas tela_de_trapacas;
static TelaDeTrapacas tela_antes_do_risco;
static TipoDePedido trapaca_em_andamento;
static int grupo_destacado;
static int servico_destacado;
static int carta_destacada;
static int valor_do_seletor = 14;
static int naipe_do_seletor = POKER_SPADES;
static const char *aviso_das_trapacas;
static PedidoTrapaca pedido_em_espera;
static double inicio_da_tela;
static double inicio_das_trapacas;

static TipoDeAviso aviso_aberto;
static double inicio_do_aviso;
static bool aviso_tem_categoria;
static PokerCategory aviso_categoria;
static PokerCard aviso_cartas[2];
static bool aviso_morreu;
static int aviso_balas_antes;
static int aviso_balas;

/* Tempos do aviso da roleta, em segundos desde que ele abre: o tambor gira com
 * as balas de antes e, se o jogador sobreviveu, só depois do click a bala nova
 * entra na câmara. */
#define ROLETA_GIRO 1.1
#define ROLETA_BALA_ENTRA 1.35
#define ROLETA_BALA_DURA 0.45

/* Recado curto no alto da mesa (uma trapaça que não pede tela própria). */
static char texto_do_recado[TAMANHO_LINHA];
static Icone icone_do_recado;
static double inicio_do_recado = -100.0;

/* O que o desenho do quadro anterior viu da partida, para a leitura de entrada consultar. */
static bool vez_do_jogador_vista;
static PokerStatus trapaca_status[PEDIDO_TOTAL];
static bool trapaca_vale_para_a_carta[PEDIDO_TOTAL][2];
static PokerCard cartas_a_vista[10];
static int total_de_cartas_a_vista;

/* O evento de distribuição fixa as cartas do adversário e seus dorsos nesta mão. */
static PokerCard cartas_do_adversario[2];
static bool marcou_carta_do_adversario[2];
static bool adversario_recebeu_cartas;
static int carta_marcada_ampliada = -1;
static bool cartas_do_adversario_visiveis;
static double inicio_da_revelacao = -1.0;
static bool revelacao_em_andamento;

static const Rectangle AREAS_DO_ADVERSARIO[2] = {
    { 766.0f, 412.0f, 94.0f, 132.0f },
    { 872.0f, 412.0f, 94.0f, 132.0f }
};

static const Rectangle AREAS_DO_JOGADOR[2] = {
    { 314.0f, 412.0f, 94.0f, 132.0f },
    { 420.0f, 412.0f, 94.0f, 132.0f }
};

static const Rectangle AREA_DO_POTE = { 554.0f, 184.0f, 172.0f, 60.0f };
static const Rectangle AREA_DAS_FICHAS_DO_JOGADOR = { 30.0f, 526.0f, 200.0f, 62.0f };
static const Rectangle AREA_DAS_FICHAS_DO_ADVERSARIO = { 1050.0f, 526.0f, 200.0f, 62.0f };
static const Rectangle AREA_DA_SUSPEITA = { 32.0f, 642.0f, 200.0f, 34.0f };

/* A aposta na frente de cada um, do rótulo do blind ao valor (ver ui/apostas_mesa.c). */
static const Rectangle AREA_DA_APOSTA_DO_JOGADOR = { 250.0f, 296.0f, 120.0f, 104.0f };
static const Rectangle AREA_DA_APOSTA_DO_ADVERSARIO = { 910.0f, 296.0f, 120.0f, 104.0f };

/* A melhor mão do jogador: o título, as cinco cartas em cantos de 32 px a cada 35 e o nome. */
static const Rectangle AREA_DA_MELHOR_MAO = { 554.0f, 446.0f, 5.0f * 35.0f - 3.0f, 100.0f };

/* O guia do tutorial (ver interface_mesa_guiar). guia é o passo atual, ou NULL fora do
 * tutorial; guia_a_vista é o passo cuja caixa apareceu no último desenho, ou NULL enquanto
 * ela espera o adversário, uma animação ou um aviso. */
static const TutorialPasso *guia;
static int guia_numero;
static int guia_total;
static const TutorialPasso *guia_a_vista;
static double inicio_do_guia;
static double inicio_do_passo;

/** Indica se a mesa aceita a tarefa agora: fora do tutorial, sempre; nele, só a do passo à vista. */
static bool guia_deixa(TutorialTarefa tarefa)
{
    return guia == NULL || (guia_a_vista != NULL && guia_a_vista->tarefa == tarefa);
}

static bool carta_esta_a_vista(PokerCard carta)
{
    for (int i = 0; i < total_de_cartas_a_vista; i++) {
        if (cartas_a_vista[i].rank == carta.rank && cartas_a_vista[i].suit == carta.suit)
            return true;
    }

    return false;
}

static PedidoTrapaca montar_pedido(TipoDePedido tipo, int carta_da_mao, PokerCard carta)
{
    PedidoTrapaca pedido = { tipo, carta_da_mao, carta };

    return pedido;
}

/** Diz por que uma trapaça não pode ser escolhida agora. */
static const char *motivo_da_trapaca(PokerStatus status)
{
    if (guia != NULL)
        return "No tutorial, use a trapaça que a caixa pede.";

    switch (status) {
        case POKER_ERR_CHIPS:
            return "Você não tem fichas para pagar isso.";

        case POKER_ERR_ACTION:
            return "Isso não vale agora.";

        default:
            break;
    }

    return "Indisponível agora.";
}

/** Troca a tela das trapaças e marca quando ela abriu, para as animações. */
static void trocar_tela(TelaDeTrapacas nova)
{
    tela_de_trapacas = nova;
    inicio_da_tela = GetTime();
    aviso_das_trapacas = NULL;
}

static void fechar_trapacas(void)
{
    tela_de_trapacas = TRAPACAS_FECHADAS;
    aviso_das_trapacas = NULL;
}

/** Abre o menu das trapaças, se for a vez do jogador. No tutorial, só no passo que pede uma. */
static void abrir_trapacas(void)
{
    if (!vez_do_jogador_vista || !guia_deixa(TUTORIAL_TRAPACEAR))
        return;

    trocar_tela(TRAPACAS_MENU);
    inicio_das_trapacas = inicio_da_tela;
    grupo_destacado = 0;
}

/** Se o grupo pode ser usado agora; o suborno vale se algum dos três serviços vale. */
static PokerStatus situacao_do_grupo(int grupo)
{
    PokerStatus primeiro = POKER_OK;

    if (grupo < 0 || grupo >= GRUPOS_DE_TRAPACA)
        return POKER_ERR_ARGUMENT;

    if (grupo != GRUPO_SUBORNO)
        return trapaca_status[PEDIDO_DO_GRUPO[grupo]];

    for (int i = 0; i < 3; i++) {
        PokerStatus status = trapaca_status[SERVICOS_DO_SUBORNO[i]];

        if (status == POKER_OK)
            return POKER_OK;
        if (i == 0)
            primeiro = status;
    }

    return primeiro;
}

/** Guarda o pedido pronto e mostra o risco antes de tentar. */
static void mostrar_risco(PedidoTrapaca pedido)
{
    pedido_em_espera = pedido;
    tela_antes_do_risco = tela_de_trapacas;
    trocar_tela(TRAPACAS_RISCO);
}

/** Põe o cursor da grade numa carta que o jogador não vê, se a atual estiver à vista. */
static void ajustar_cursor_da_grade(void)
{
    for (int tentativa = 0; tentativa < 52; tentativa++) {
        PokerCard carta = { valor_do_seletor, (PokerSuit)naipe_do_seletor };

        if (!carta_esta_a_vista(carta))
            return;

        valor_do_seletor = valor_do_seletor >= 14 ? 2 : valor_do_seletor + 1;
        if (valor_do_seletor == 2)
            naipe_do_seletor = (naipe_do_seletor + 3) % 4;
    }
}

/** Escolhe uma das cinco trapaças: abre o passo seguinte ou o risco. */
static void escolher_grupo(int grupo)
{
    PokerStatus status = situacao_do_grupo(grupo);
    PokerCard nenhuma = { 0, POKER_CLUBS };

    if (status != POKER_OK) {
        aviso_das_trapacas = motivo_da_trapaca(status);
        return;
    }

    grupo_destacado = grupo;

    switch ((GrupoDeTrapaca)grupo) {
        case GRUPO_BEBIDA:
        case GRUPO_CUMPLICE:
            mostrar_risco(montar_pedido(PEDIDO_DO_GRUPO[grupo], 0, nenhuma));
            break;

        case GRUPO_MANGA:
        case GRUPO_MARCAR:
            trapaca_em_andamento = PEDIDO_DO_GRUPO[grupo];
            carta_destacada = trapaca_vale_para_a_carta[trapaca_em_andamento][0] ? 0 : 1;
            trocar_tela(TRAPACAS_CARTA_DA_MAO);
            break;

        case GRUPO_SUBORNO:
            servico_destacado = 0;
            for (int i = 0; i < 3; i++) {
                if (trapaca_status[SERVICOS_DO_SUBORNO[i]] == POKER_OK) {
                    servico_destacado = i;
                    break;
                }
            }
            trocar_tela(TRAPACAS_SUBORNO);
            break;

        case GRUPOS_DE_TRAPACA:
            break;
    }
}

/** Escolhe um dos três serviços do suborno. */
static void escolher_servico(int servico)
{
    TipoDePedido tipo;

    if (servico < 0 || servico > 2)
        return;

    servico_destacado = servico;
    tipo = SERVICOS_DO_SUBORNO[servico];

    if (trapaca_status[tipo] != POKER_OK) {
        aviso_das_trapacas = motivo_da_trapaca(trapaca_status[tipo]);
        return;
    }

    if (tipo == PEDIDO_SUBORNO_VER) {
        mostrar_risco(montar_pedido(tipo, 0, (PokerCard){ 0, POKER_CLUBS }));
        return;
    }

    trapaca_em_andamento = tipo;
    ajustar_cursor_da_grade();
    trocar_tela(TRAPACAS_ESCOLHER_CARTA);
}

/** Escolhe a carta da mão (0 ou 1) para marcar ou trocar pela da manga. */
static void escolher_carta_da_mao(int carta)
{
    if (carta < 0 || carta > 1)
        return;

    carta_destacada = carta;

    if (!trapaca_vale_para_a_carta[trapaca_em_andamento][carta]) {
        aviso_das_trapacas = trapaca_em_andamento == PEDIDO_MARCAR_CARTA
            ? "Essa carta já está marcada." : "Essa carta não pode ir para a manga.";
        return;
    }

    mostrar_risco(montar_pedido(trapaca_em_andamento, carta, (PokerCard){ 0, POKER_CLUBS }));
}

/** Pede ao dealer a carta do cursor da grade, se o jogador ainda não a vê. */
static void escolher_carta_da_grade(void)
{
    PokerCard carta = { valor_do_seletor, (PokerSuit)naipe_do_seletor };

    if (carta_esta_a_vista(carta)) {
        aviso_das_trapacas = "Você já vê essa carta. Peça outra.";
        return;
    }

    mostrar_risco(montar_pedido(trapaca_em_andamento, 0, carta));
}

/** Põe o cursor da grade na carta da posição (linha de espadas em cima, paus embaixo). */
static void cursor_na_posicao(int posicao)
{
    naipe_do_seletor = 3 - posicao / 13;
    valor_do_seletor = posicao % 13 + 2;
}

/** Lê o teclado e o mouse enquanto as telas das trapaças estão abertas. */
static void ler_entrada_das_trapacas(EntradaMesa *entrada)
{
    int botao = botao_clicado();
    int sob = mouse_se_moveu() ? botao_sob_o_mouse() : BOTAO_NENHUM;
    bool voltar = IsKeyPressed(KEY_ESCAPE) || botao == BOTAO_VOLTAR_DAS_TRAPACAS;
    bool confirmar = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE);
    bool acima = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W);
    bool abaixo = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S);

    switch (tela_de_trapacas) {
        case TRAPACAS_MENU:
            if (voltar || IsKeyPressed(KEY_T)) {
                fechar_trapacas();
                return;
            }

            for (int i = 0; i < GRUPOS_DE_TRAPACA; i++) {
                if (IsKeyPressed(KEY_ONE + i)) {
                    escolher_grupo(i);
                    return;
                }
            }

            if (acima)
                grupo_destacado = (grupo_destacado + GRUPOS_DE_TRAPACA - 1) % GRUPOS_DE_TRAPACA;
            else if (abaixo)
                grupo_destacado = (grupo_destacado + 1) % GRUPOS_DE_TRAPACA;

            if (acima || abaixo)
                aviso_das_trapacas = NULL;

            if (sob >= BOTAO_TRAPACA && sob < BOTAO_TRAPACA + GRUPOS_DE_TRAPACA)
                grupo_destacado = sob - BOTAO_TRAPACA;

            if (botao >= BOTAO_TRAPACA && botao < BOTAO_TRAPACA + GRUPOS_DE_TRAPACA) {
                grupo_destacado = botao - BOTAO_TRAPACA;
                aviso_das_trapacas = NULL;
            }

            if (confirmar || botao == BOTAO_USAR)
                escolher_grupo(grupo_destacado);
            return;

        case TRAPACAS_SUBORNO:
            if (voltar) {
                trocar_tela(TRAPACAS_MENU);
                return;
            }

            for (int i = 0; i < 3; i++) {
                if (IsKeyPressed(KEY_ONE + i)) {
                    escolher_servico(i);
                    return;
                }
            }

            if (acima)
                servico_destacado = (servico_destacado + 2) % 3;
            else if (abaixo)
                servico_destacado = (servico_destacado + 1) % 3;

            if (sob >= BOTAO_OPCAO_DO_SUBORNO && sob < BOTAO_OPCAO_DO_SUBORNO + 3)
                servico_destacado = sob - BOTAO_OPCAO_DO_SUBORNO;

            if (botao >= BOTAO_OPCAO_DO_SUBORNO && botao < BOTAO_OPCAO_DO_SUBORNO + 3)
                escolher_servico(botao - BOTAO_OPCAO_DO_SUBORNO);
            else if (confirmar || botao == BOTAO_USAR)
                escolher_servico(servico_destacado);
            return;

        case TRAPACAS_CARTA_DA_MAO:
            if (voltar) {
                trocar_tela(TRAPACAS_MENU);
                return;
            }

            if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_RIGHT))
                carta_destacada = 1 - carta_destacada;

            for (int i = 0; i < 2; i++) {
                if (IsKeyPressed(KEY_ONE + i) || botao == BOTAO_CARTA_DA_MAO + i) {
                    escolher_carta_da_mao(i);
                    return;
                }
            }

            if (sob == BOTAO_CARTA_DA_MAO || sob == BOTAO_CARTA_DA_MAO + 1)
                carta_destacada = sob - BOTAO_CARTA_DA_MAO;

            if (confirmar || botao == BOTAO_USAR)
                escolher_carta_da_mao(carta_destacada);
            return;

        case TRAPACAS_ESCOLHER_CARTA:
            if (voltar) {
                trocar_tela(TRAPACAS_SUBORNO);
                return;
            }

            if (IsKeyPressed(KEY_RIGHT))
                valor_do_seletor = valor_do_seletor >= 14 ? 2 : valor_do_seletor + 1;
            else if (IsKeyPressed(KEY_LEFT))
                valor_do_seletor = valor_do_seletor <= 2 ? 14 : valor_do_seletor - 1;

            /* As linhas da grade vão de espadas, em cima, a paus. */
            if (acima)
                naipe_do_seletor = (naipe_do_seletor + 1) % 4;
            else if (abaixo)
                naipe_do_seletor = (naipe_do_seletor + 3) % 4;

            if (sob >= BOTAO_GRADE && sob < BOTAO_GRADE + 52)
                cursor_na_posicao(sob - BOTAO_GRADE);

            if (botao >= BOTAO_GRADE && botao < BOTAO_GRADE + 52) {
                cursor_na_posicao(botao - BOTAO_GRADE);
                escolher_carta_da_grade();
            } else if (confirmar || botao == BOTAO_USAR) {
                escolher_carta_da_grade();
            }
            return;

        case TRAPACAS_RISCO:
            if (voltar || botao == BOTAO_RECUAR) {
                trocar_tela(tela_antes_do_risco);
                return;
            }

            if (confirmar || botao == BOTAO_CONTINUAR_TRAPACA) {
                entrada->pedido = pedido_em_espera;
                fechar_trapacas();
            }
            return;

        case TRAPACAS_FECHADAS:
            return;
    }
}

/**
 * Abre a cartilha das mãos já na mão que o jogador tem agora. Se ela ainda não
 * está à vista, porque uma carta está sendo dada ou virada, a cartilha abre na
 * mais forte e vai para a mão dele quando a carta acaba de virar.
 */
static void abrir_cartilha(void)
{
    cartilha_aberta = true;
    inicio_da_cartilha = GetTime();
    mao_destacada = jogador_tem_mao ? (int)POKER_STRAIGHT_FLUSH - (int)categoria_do_jogador_vista : 0;
    cartilha_segue_a_mao = !jogador_tem_mao;
}

/**
 * Entrada com a cartilha aberta: 1 a 9, as setas ou o mouse escolhem a mão, e
 * ESC, M, o botão de voltar ou um clique fora dos painéis a fecham.
 */
static void ler_entrada_da_cartilha(void)
{
    int botao = botao_clicado();
    int sob = mouse_se_moveu() ? botao_sob_o_mouse() : BOTAO_NENHUM;
    int antes = mao_destacada;
    bool clique_fora = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
                       !mouse_sobre(CARTILHA_LISTA) && !mouse_sobre(CARTILHA_DETALHE);

    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_M) || botao == BOTAO_FECHAR_CARTILHA || clique_fora) {
        cartilha_aberta = false;
        return;
    }

    for (int i = 0; i < MAOS_NA_CARTILHA; i++) {
        if (IsKeyPressed(KEY_ONE + i))
            mao_destacada = i;
    }

    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
        mao_destacada = (mao_destacada + MAOS_NA_CARTILHA - 1) % MAOS_NA_CARTILHA;
    else if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
        mao_destacada = (mao_destacada + 1) % MAOS_NA_CARTILHA;

    if (sob >= BOTAO_MAO_DA_CARTILHA && sob < BOTAO_MAO_DA_CARTILHA + MAOS_NA_CARTILHA)
        mao_destacada = sob - BOTAO_MAO_DA_CARTILHA;

    if (botao >= BOTAO_MAO_DA_CARTILHA && botao < BOTAO_MAO_DA_CARTILHA + MAOS_NA_CARTILHA)
        mao_destacada = botao - BOTAO_MAO_DA_CARTILHA;

    if (mao_destacada != antes)
        cartilha_segue_a_mao = false;
}

/* O seletor de aposta do último quadro, para a leitura de entrada do seguinte consultar. */
static FaixaDeAposta faixa_da_aposta;
static SeletorAposta seletor_da_aposta;
static bool seletor_da_aposta_visivel;
static bool arrastando_o_trilho;

/* As frações do pote dos atalhos do seletor: 1/2, 3/4 e o pote inteiro. */
static const int NUMERADOR_DA_FRACAO[SELETOR_FRACOES] = { 1, 3, 1 };
static const int DENOMINADOR_DA_FRACAO[SELETOR_FRACOES] = { 2, 4, 1 };
static const char *const ROTULO_DA_FRACAO[SELETOR_FRACOES] = { "½", "¾", "POTE" };

/**
 * Entrada do seletor de aposta: os atalhos de fração do pote, a barra que se arrasta e a roda do
 * mouse sobre a tira (que anda um big blind por giro). Os botões de menos e de mais seguem com
 * os de sempre.
 */
static void ler_entrada_do_seletor(EntradaMesa *entrada, bool *roda_do_mouse)
{
    int clicado = botao_clicado();

    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) || !seletor_da_aposta_visivel)
        arrastando_o_trilho = false;

    if (!seletor_da_aposta_visivel)
        return;

    if (clicado >= BOTAO_FRACAO_DO_POTE && clicado < BOTAO_FRACAO_DO_POTE + SELETOR_FRACOES) {
        int fracao = clicado - BOTAO_FRACAO_DO_POTE;

        entrada->definir_aposta = true;
        entrada->aposta_definida = faixa_aposta_fracao_do_pote(&faixa_da_aposta, NUMERADOR_DA_FRACAO[fracao],
                                                                 DENOMINADOR_DA_FRACAO[fracao]);
    } else if (clicado == BOTAO_TRILHO) {
        arrastando_o_trilho = true;
    }

    if (arrastando_o_trilho) {
        entrada->definir_aposta = true;
        entrada->aposta_definida = seletor_aposta_no_trilho(&seletor_da_aposta, &faixa_da_aposta,
                                                            posicao_do_mouse().x);
    } else if (mouse_sobre(seletor_da_aposta.area)) {
        float roda = GetMouseWheelMove();

        if (roda != 0.0f) {
            entrada->ajuste_aposta = roda > 0.0f ? 1 : -1;
            *roda_do_mouse = true;
        }
    }
}

EntradaMesa interface_mesa_ler_entrada(void)
{
    EntradaMesa entrada = { COMANDO_NENHUM, 0, false, false, { PEDIDO_NENHUM, 0, { 0, POKER_CLUBS } }, false, false,
                            false, 0 };
    bool roda_do_mouse = false;

    if (cartilha_aberta) {
        ler_entrada_da_cartilha();
        entrada.fechou_cartilha = !cartilha_aberta;
        return entrada;
    }

    if (carta_marcada_ampliada >= 0) {
        if (IsKeyPressed(KEY_ESCAPE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            carta_marcada_ampliada = -1;
        return entrada;
    }

    if (aviso_aberto != AVISO_NENHUM) {
        /* Um instante de espera evita fechar o aviso com a mesma tecla que o abriu; na
         * roleta, a espera cobre o giro do tambor e a bala nova entrando, para o
         * resultado sempre aparecer. */
        double espera = aviso_aberto != AVISO_ROLETA ? 0.4
                        : aviso_balas > aviso_balas_antes ? ROLETA_BALA_ENTRA + ROLETA_BALA_DURA
                        : ROLETA_GIRO + 0.1;
        bool pode_fechar = painel_progresso(inicio_do_aviso, espera) >= 1.0f;

        if (pode_fechar && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                            IsKeyPressed(KEY_ESCAPE) || botao_clicado() == BOTAO_FECHAR_AVISO))
            aviso_aberto = AVISO_NENHUM;
        return entrada;
    }

    /* M ou o botão MÃOS abrem a cartilha sempre que o botão está clicável na mesa, até
     * no meio de uma animação: ela só segura a partida, sem mudar nada nela. */
    if (cartilha_disponivel && (IsKeyPressed(KEY_M) || botao_clicado() == BOTAO_CARTILHA)) {
        abrir_cartilha();
        return entrada;
    }

    if (animacoes_ativas()) {
        entrada.voltar = IsKeyPressed(KEY_ESCAPE);
        return entrada;
    }

    if (revelacao_em_andamento) {
        entrada.voltar = IsKeyPressed(KEY_ESCAPE) || botao_clicado() == BOTAO_VOLTAR_DA_MESA;
        return entrada;
    }

    if (cartas_do_adversario_visiveis && tela_de_trapacas == TRAPACAS_FECHADAS &&
        IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        for (int i = 0; i < 2; i++) {
            if (marcou_carta_do_adversario[i] &&
                CheckCollisionPointRec(posicao_do_mouse(), AREAS_DO_ADVERSARIO[i])) {
                carta_marcada_ampliada = i;
                return entrada;
            }
        }
    }

    if (tela_de_trapacas != TRAPACAS_FECHADAS) {
        ler_entrada_das_trapacas(&entrada);
        return entrada;
    }

    if (IsKeyPressed(KEY_T))
        abrir_trapacas();

    if (IsKeyPressed(KEY_F)) {
        entrada.comando = COMANDO_DESISTIR;
    } else if (IsKeyPressed(KEY_C)) {
        entrada.comando = COMANDO_PASSAR_OU_PAGAR;
    } else if (IsKeyPressed(KEY_R)) {
        entrada.comando = COMANDO_APOSTAR;
    } else if (IsKeyPressed(KEY_A)) {
        entrada.comando = COMANDO_ALL_IN;
    }

    if (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP)) {
        entrada.ajuste_aposta = 1;
    } else if (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN)) {
        entrada.ajuste_aposta = -1;
    }

    entrada.continuar = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE);
    entrada.voltar = IsKeyPressed(KEY_ESCAPE);

    ler_entrada_do_seletor(&entrada, &roda_do_mouse);

    switch (botao_clicado()) {
        case BOTAO_DESISTIR:
            entrada.comando = COMANDO_DESISTIR;
            break;

        case BOTAO_PASSAR_OU_PAGAR:
            entrada.comando = COMANDO_PASSAR_OU_PAGAR;
            break;

        case BOTAO_APOSTAR:
            entrada.comando = COMANDO_APOSTAR;
            break;

        case BOTAO_ALL_IN:
            entrada.comando = COMANDO_ALL_IN;
            break;

        case BOTAO_AUMENTAR:
            entrada.ajuste_aposta = 1;
            break;

        case BOTAO_DIMINUIR:
            entrada.ajuste_aposta = -1;
            break;

        case BOTAO_CONTINUAR:
            entrada.continuar = true;
            break;

        case BOTAO_VOLTAR_DA_MESA:
            entrada.voltar = true;
            break;

        case BOTAO_TRAPACAS:
            abrir_trapacas();
            break;

        default:
            break;
    }

    entrada.ajuste_rapido = entrada.ajuste_aposta != 0 &&
                            (roda_do_mouse || IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT));

    /* No tutorial, a tecla ou o clique duplo que fechou a caixa anterior não pode passar
     * também por esta antes de o jogador a ver. */
    if (guia != NULL && painel_progresso(inicio_do_passo, 0.3) < 1.0f)
        entrada.continuar = false;

    return entrada;
}

bool interface_mesa_modal_aberto(void)
{
    return cartilha_aberta || carta_marcada_ampliada >= 0 || aviso_aberto != AVISO_NENHUM;
}

/**
 * Escreve o texto curto de uma carta: valor e inicial do naipe (P paus,
 * O ouros, C copas, E espadas).
 */
static void texto_da_carta(PokerCard carta, char *saida, size_t tamanho)
{
    static const char *VALORES[] = {
        "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A"
    };
    static const char NAIPES[] = {'P', 'O', 'C', 'E'};

    snprintf(saida, tamanho, "%s%c", VALORES[carta.rank - 2], NAIPES[carta.suit]);
}

/** Escreve o texto de uma lista de cartas separadas por espaço. */
static void texto_das_cartas(const PokerCard *cartas, int quantidade, char *saida, size_t tamanho)
{
    saida[0] = '\0';

    for (int i = 0; i < quantidade; i++) {
        char carta[8];
        size_t usado = strlen(saida);

        texto_da_carta(cartas[i], carta, sizeof carta);
        snprintf(saida + usado, tamanho - usado, "%s%s", i > 0 ? " " : "", carta);
    }
}

/** Guarda uma linha no registro dos últimos eventos, descartando a mais antiga. */
static void guardar_linha(const char *linha)
{
    if (eventos_registrados == EVENTOS_NO_REGISTRO) {
        memmove(registro_de_eventos[0], registro_de_eventos[1],
                (EVENTOS_NO_REGISTRO - 1) * TAMANHO_LINHA);
        eventos_registrados--;
    }

    snprintf(registro_de_eventos[eventos_registrados++], TAMANHO_LINHA, "%s", linha);
}

static const char *nome_do_assento(int assento)
{
    return assento == TORNEIO_ASSENTO_JOGADOR ? "Você" : "Adversário";
}

static const char *nome_da_acao(PokerActionType acao)
{
    switch (acao) {
        case POKER_FOLD:
            return "desistiu";

        case POKER_CHECK:
            return "passou";

        case POKER_CALL:
            return "pagou";

        case POKER_BET:
            return "apostou";

        case POKER_RAISE:
            return "aumentou";

        case POKER_ALL_IN:
            return "foi all-in";
    }

    return "?";
}

void interface_mesa_limpar_eventos(void)
{
    eventos_registrados = 0;
    inicio_da_revelacao = -1.0;
    revelacao_em_andamento = false;
    adversario_recebeu_cartas = false;
    marcou_carta_do_adversario[0] = false;
    marcou_carta_do_adversario[1] = false;
    carta_marcada_ampliada = -1;
    cartas_do_adversario_visiveis = false;
    aviso_aberto = AVISO_NENHUM;
    inicio_do_recado = -100.0;
    cartilha_aberta = false;
    cartilha_disponivel = false;
    interface_mesa_guiar(NULL, 0, 0);
    fechar_trapacas();
    animacoes_cancelar();
}

static const char *nome_da_trapaca(TipoDePedido pedido)
{
    switch (pedido) {
        case PEDIDO_BEBIDA:
            return "bebida batizada";

        case PEDIDO_CUMPLICE:
            return "cúmplice";

        case PEDIDO_MARCAR_CARTA:
            return "carta marcada";

        case PEDIDO_SUBORNO_MESA:
        case PEDIDO_SUBORNO_MAO:
        case PEDIDO_SUBORNO_VER:
            return "suborno do dealer";

        case PEDIDO_MANGA:
            return "ás na manga";

        case PEDIDO_NENHUM:
        case PEDIDO_TOTAL:
            break;
    }

    return "trapaça";
}

/** Escreve a linha do registro que conta o que uma trapaça fez. */
static void linha_da_trapaca(const EventoTrapaca *trapaca, char *linha, size_t tamanho)
{
    char c0[8] = "";
    char c1[8] = "";
    const char *nome = nome_da_trapaca(trapaca->pedido);
    long long custo = (long long)trapaca->custo;

    if (trapaca->quantidade_de_cartas > 0) {
        texto_da_carta(trapaca->cartas[0], c0, sizeof c0);
    }

    if (trapaca->quantidade_de_cartas > 1) {
        texto_da_carta(trapaca->cartas[1], c1, sizeof c1);
    }

    if (trapaca->resultado == TRAPACA_DESCOBERTA) {
        snprintf(linha, tamanho, "Descoberto! (%s)", nome);
        return;
    }

    if (trapaca->resultado == TRAPACA_RECUSADA) {
        if (trapaca->na_distribuicao) {
            snprintf(linha, tamanho, "O dealer não achou a carta %s", c0);
        } else {
            snprintf(linha, tamanho, "O dealer pegou o dinheiro (-%lld) e não fez nada", custo);
        }

        return;
    }

    switch (trapaca->pedido) {
        case PEDIDO_BEBIDA:
            snprintf(linha, tamanho, "Bebida batizada: o adversário está embriagado");
            break;

        case PEDIDO_CUMPLICE:
            snprintf(linha, tamanho, "Cúmplice (-%lld): o adversário tem %s", custo,
                     trapaca->tem_categoria ? poker_category_name(trapaca->categoria) : "?");
            break;

        case PEDIDO_MARCAR_CARTA:
            if (trapaca->na_distribuicao) {
                snprintf(linha, tamanho, "Sua carta marcada %s está na mão do adversário", c0);
            } else {
                snprintf(linha, tamanho, "Carta marcada: %s", c0);
            }

            break;

        case PEDIDO_SUBORNO_MESA:
            if (trapaca->na_distribuicao) {
                snprintf(linha, tamanho, "O dealer pôs %s na mesa", c0);
            } else {
                snprintf(linha, tamanho, "Dealer subornado (-%lld): %s será a próxima carta da mesa", custo, c0);
            }

            break;

        case PEDIDO_SUBORNO_MAO:
            if (trapaca->na_distribuicao) {
                snprintf(linha, tamanho, "O dealer entregou %s a você", c0);
            } else {
                snprintf(linha, tamanho, "Dealer subornado (-%lld): você receberá %s na próxima mão", custo, c0);
            }

            break;

        case PEDIDO_SUBORNO_VER:
            snprintf(linha, tamanho, "Dealer subornado (-%lld): o adversário tem %s %s", custo, c0, c1);
            break;

        case PEDIDO_MANGA:
            snprintf(linha, tamanho, "Ás na manga: você pegou %s e guardou %s", c0, c1);
            break;

        case PEDIDO_NENHUM:
        case PEDIDO_TOTAL:
            snprintf(linha, tamanho, "Trapaça");
            break;
    }
}

static Icone icone_do_pedido(TipoDePedido pedido)
{
    switch (pedido) {
        case PEDIDO_BEBIDA: return ICONE_GARRAFA;
        case PEDIDO_CUMPLICE: return ICONE_BINOCULO;
        case PEDIDO_MARCAR_CARTA: return ICONE_MARCA;
        case PEDIDO_SUBORNO_MESA: return ICONE_CARTA_MESA;
        case PEDIDO_SUBORNO_MAO: return ICONE_CARTA_MAO;
        case PEDIDO_SUBORNO_VER: return ICONE_OLHO;
        case PEDIDO_MANGA: return ICONE_AS;
        case PEDIDO_NENHUM:
        case PEDIDO_TOTAL:
            break;
    }

    return ICONE_MASCARA;
}

static void abrir_aviso(TipoDeAviso tipo)
{
    aviso_aberto = tipo;
    inicio_do_aviso = GetTime();
}

static void mostrar_recado(const char *texto, Icone icone)
{
    snprintf(texto_do_recado, sizeof texto_do_recado, "%s", texto);
    icone_do_recado = icone;
    inicio_do_recado = GetTime();
}

/** Decide como mostrar o que uma trapaça fez: uma tela própria ou um recado na mesa. */
static void mostrar_resultado_da_trapaca(const EventoTrapaca *trapaca, const char *linha)
{
    if (trapaca->resultado == TRAPACA_DESCOBERTA) {
        abrir_aviso(AVISO_DESCOBERTO);
        return;
    }

    if (trapaca->resultado == TRAPACA_SUCESSO && !trapaca->na_distribuicao) {
        switch (trapaca->pedido) {
            case PEDIDO_CUMPLICE:
                aviso_tem_categoria = trapaca->tem_categoria;
                aviso_categoria = trapaca->categoria;
                abrir_aviso(AVISO_CUMPLICE);
                return;

            case PEDIDO_SUBORNO_VER:
                if (trapaca->quantidade_de_cartas == 2) {
                    aviso_cartas[0] = trapaca->cartas[0];
                    aviso_cartas[1] = trapaca->cartas[1];
                    abrir_aviso(AVISO_CARTAS_VISTAS);
                    return;
                }
                break;

            case PEDIDO_BEBIDA:
                abrir_aviso(AVISO_BEBIDA);
                return;

            default:
                break;
        }
    }

    mostrar_recado(linha, icone_do_pedido(trapaca->pedido));
}

void interface_mesa_registrar_evento(const EventoJogo *evento)
{
    char linha[TAMANHO_LINHA];
    char cartas[64];
    static const char *RUAS[] = {"Pré-flop", "Flop", "Turn", "River"};

    apostas_mesa_registrar_evento(evento);

    switch (evento->tipo) {
        case EVENTO_MAO_INICIADA:
            inicio_da_revelacao = -1.0;
            revelacao_em_andamento = false;
            adversario_recebeu_cartas = false;
            marcou_carta_do_adversario[0] = false;
            marcou_carta_do_adversario[1] = false;
            carta_marcada_ampliada = -1;
            cartas_do_adversario_visiveis = false;
            animacoes_comecar_embaralhamento();
            snprintf(linha, sizeof linha, "Nova mão: dealer %s, blinds %lld/%lld",
                     nome_do_assento(evento->mao_iniciada.dealer),
                     (long long)evento->mao_iniciada.pequeno_blind,
                     (long long)evento->mao_iniciada.grande_blind);
            guardar_linha(linha);
            break;

        case EVENTO_ACAO:
            snprintf(linha, sizeof linha, "%s %s (colocou %lld, pote %lld)",
                     nome_do_assento(evento->acao.assento),
                     nome_da_acao(evento->acao.acao),
                     (long long)evento->acao.fichas_colocadas,
                     (long long)evento->acao.pote);
            guardar_linha(linha);
            break;

        case EVENTO_BOARD_REVELADO:
            animacoes_board_revelado(evento->board.quantidade);
            texto_das_cartas(evento->board.cartas, evento->board.quantidade, cartas, sizeof cartas);
            snprintf(linha, sizeof linha, "%s: %s", RUAS[evento->board.rua], cartas);
            guardar_linha(linha);
            break;

        case EVENTO_SHOWDOWN:
            snprintf(linha, sizeof linha, "Showdown: você com %s, adversário com %s",
                     poker_category_name(evento->showdown.valor[TORNEIO_ASSENTO_JOGADOR].category),
                     poker_category_name(evento->showdown.valor[TORNEIO_ASSENTO_ADVERSARIO].category));
            guardar_linha(linha);
            break;

        case EVENTO_POTE_PAGO:
            snprintf(linha, sizeof linha, "Pote de %lld: %s",
                     (long long)(evento->pote.pote - evento->pote.devolucao[0] - evento->pote.devolucao[1]),
                     evento->pote.vencedores == 1u ? "você ganhou"
                     : evento->pote.vencedores == 2u ? "o adversário ganhou"
                     : "empate");
            guardar_linha(linha);
            break;

        case EVENTO_TRAPACA:
            if (evento->trapaca.pedido == PEDIDO_MARCAR_CARTA &&
                evento->trapaca.resultado == TRAPACA_SUCESSO &&
                evento->trapaca.na_distribuicao &&
                evento->trapaca.quantidade_de_cartas == 1 && adversario_recebeu_cartas) {
                PokerCard marcada = evento->trapaca.cartas[0];

                for (int i = 0; i < 2; i++) {
                    if (cartas_do_adversario[i].rank == marcada.rank &&
                        cartas_do_adversario[i].suit == marcada.suit)
                        marcou_carta_do_adversario[i] = true;
                }
            }

            linha_da_trapaca(&evento->trapaca, linha, sizeof linha);
            guardar_linha(linha);
            mostrar_resultado_da_trapaca(&evento->trapaca, linha);
            break;

        case EVENTO_ROLETA:
            if (evento->roleta.morreu) {
                snprintf(linha, sizeof linha, "Roleta russa (%s): BANG! Você morreu",
                         evento->roleta.por_falencia ? "falência" : "trapaça descoberta");
            } else {
                snprintf(linha, sizeof linha, "Roleta (%s): click, você sobreviveu (agora %d balas)",
                         evento->roleta.por_falencia ? "falência" : "trapaça descoberta",
                         evento->roleta.balas_depois);
            }

            guardar_linha(linha);
            aviso_morreu = evento->roleta.morreu;
            aviso_balas_antes = evento->roleta.balas_antes;
            aviso_balas = evento->roleta.balas_depois;
            abrir_aviso(AVISO_ROLETA);
            break;

        case EVENTO_SEGUNDA_VIDA:
            snprintf(linha, sizeof linha, "%s caiu, mas se levanta de novo com %lld fichas!",
                     partida_nome_do_adversario(evento->segunda_vida.confronto),
                     (long long)evento->segunda_vida.fichas);
            guardar_linha(linha);
            break;

        case EVENTO_CARTAS_DISTRIBUIDAS:
            if (evento->cartas_distribuidas.assento == TORNEIO_ASSENTO_ADVERSARIO) {
                cartas_do_adversario[0] = evento->cartas_distribuidas.cartas[0];
                cartas_do_adversario[1] = evento->cartas_distribuidas.cartas[1];
                adversario_recebeu_cartas = true;
            }
            break;
    }
}

/* Os botões da vez ficam no canto de baixo à direita, sobre a mesa, como nos mockups. */
#define BOTOES_DA_MESA_Y 640.0f
#define BOTOES_DA_MESA_ALTURA 50.0f
#define BOTOES_DA_MESA_DIREITA 1250.0f

/** Botão da mesa, no mesmo estilo das telas das trapaças. Só registra o clique se estiver ativo. */
static void botao_da_mesa(Rectangle area, const char *rotulo, bool principal, bool ativo, int id)
{
    painel_botao(area, rotulo, 19, principal, mouse_sobre(area), ativo);

    if (ativo)
        registrar_botao(area, id);
}

/** Botão único no canto da mesa (próxima mão, recomeçar...), em vermelho. */
static void botao_unico_da_mesa(const char *rotulo, int id)
{
    float largura = (float)texto_medir_negrito(rotulo, 19) + 100.0f;

    botao_da_mesa((Rectangle){ BOTOES_DA_MESA_DIREITA - largura, BOTOES_DA_MESA_Y, largura, BOTOES_DA_MESA_ALTURA },
                  rotulo, true, true, id);
}

/**
 * Ações da vez do jogador, alinhadas à direita: DESISTIR, PASSAR ou IGUALAR
 * (com o valor), APOSTAR ou AUMENTAR (vermelho), ALL-IN e o botão da máscara,
 * que abre as trapaças. A que não vale agora aparece apagada; no tutorial, só
 * vale a que o passo pede. O valor da aposta fica no seletor em cima deles (ver
 * ui/seletor_aposta.h).
 */
static void desenhar_acoes_do_jogador(const Partida *partida, PokerChips aposta_escolhida)
{
    PokerLegalActions legal;
    bool apostar = aposta_escolhida > 0;
    bool pode_apostar = apostar && guia_deixa(TUTORIAL_APOSTAR);
    bool pode_trapacear = guia_deixa(TUTORIAL_TRAPACEAR);
    char pagar[32];
    char valor[24];
    float y = BOTOES_DA_MESA_Y;
    float h = BOTOES_DA_MESA_ALTURA;
    float vao = 12.0f;
    Rectangle mascara = { BOTOES_DA_MESA_DIREITA - 64.0f, y, 64.0f, h };
    Rectangle all_in = { mascara.x - vao - 120.0f, y, 120.0f, h };
    Rectangle aumentar = { all_in.x - vao - 170.0f, y, 170.0f, h };
    Rectangle igualar = { aumentar.x - vao - 190.0f, y, 190.0f, h };
    Rectangle desistir = { igualar.x - vao - 150.0f, y, 150.0f, h };

    if (partida_acoes_legais(partida, &legal) != POKER_OK)
        memset(&legal, 0, sizeof legal);

    if (legal.check)
        snprintf(pagar, sizeof pagar, "PASSAR");
    else
        snprintf(pagar, sizeof pagar, "IGUALAR %lld", (long long)legal.call_cost);

    botao_da_mesa(desistir, "DESISTIR", false, legal.fold && guia == NULL, BOTAO_DESISTIR);
    botao_da_mesa(igualar, pagar, false, (legal.check || legal.call) && guia_deixa(TUTORIAL_PASSAR_OU_PAGAR),
                  BOTAO_PASSAR_OU_PAGAR);
    botao_da_mesa(aumentar, partida->mao.mesa.current_bet > 0 ? "AUMENTAR" : "APOSTAR", true, pode_apostar,
                  BOTAO_APOSTAR);
    botao_da_mesa(all_in, "ALL-IN", false, legal.all_in && guia == NULL, BOTAO_ALL_IN);

    botao_da_mesa(mascara, "", false, pode_trapacear, BOTAO_TRAPACAS);
    painel_icone(ICONE_MASCARA, (Rectangle){ mascara.x + 4.0f, mascara.y - 4.0f, mascara.width - 8.0f, h + 8.0f },
                 pode_trapacear ? PAINEL_OURO_VIVO : PAINEL_TEXTO_SUAVE);

    seletor_da_aposta_visivel = apostar && seletor_aposta_faixa(partida, &faixa_da_aposta);

    /* No tutorial, a barra termina na maior aposta do passo, e não no all-in. */
    if (seletor_da_aposta_visivel && pode_apostar && guia != NULL && faixa_da_aposta.maximo > guia->aposta_maxima)
        faixa_da_aposta.maximo = guia->aposta_maxima;

    if (seletor_da_aposta_visivel) {
        SeletorAposta seletor = seletor_aposta_posicionar(aumentar.x + aumentar.width, y - 40.0f);
        bool no_maximo = aposta_escolhida >= faixa_da_aposta.maximo;

        seletor_da_aposta = seletor;
        snprintf(valor, sizeof valor, "%lld", (long long)aposta_escolhida);

        for (int i = 0; i < SELETOR_FRACOES; i++) {
            painel_botao(seletor.fracoes[i], ROTULO_DA_FRACAO[i], 14, false, mouse_sobre(seletor.fracoes[i]),
                         pode_apostar);

            if (pode_apostar)
                registrar_botao(seletor.fracoes[i], BOTAO_FRACAO_DO_POTE + i);
        }

        botao_da_mesa(seletor.menos, "-", false, pode_apostar, BOTAO_DIMINUIR);
        botao_da_mesa(seletor.mais, "+", false, pode_apostar, BOTAO_AUMENTAR);
        seletor_aposta_desenhar_trilho(&seletor, &faixa_da_aposta, aposta_escolhida, arrastando_o_trilho);

        if (pode_apostar)
            registrar_botao(seletor.trilho, BOTAO_TRILHO);

        DrawRectangleRec(seletor.valor, Fade(PAINEL_FUNDO, 0.92f));
        DrawRectangleLinesEx(seletor.valor, 1.0f, Fade(PAINEL_OURO, 0.7f));
        texto_desenhar(valor, (int)(seletor.valor.x + (seletor.valor.width - (float)texto_medir(valor, 18)) / 2.0f),
                       (int)(seletor.valor.y + 7.0f), 18, no_maximo ? PAINEL_VERMELHO_VIVO : PAINEL_TEXTO);
    }
}

/** Escreve o nome de uma carta por extenso, como "Ás de espadas". */
static void nome_da_carta(PokerCard carta, char *saida, size_t tamanho)
{
    static const char *VALORES[] = {
        "Dois", "Três", "Quatro", "Cinco", "Seis", "Sete", "Oito", "Nove", "Dez",
        "Valete", "Dama", "Rei", "Ás"
    };
    static const char *NAIPES[] = { "paus", "ouros", "copas", "espadas" };

    if (carta.rank < 2 || carta.rank > 14 || (int)carta.suit < 0 || (int)carta.suit > 3) {
        snprintf(saida, tamanho, "?");
        return;
    }

    snprintf(saida, tamanho, "%s de %s", VALORES[carta.rank - 2], NAIPES[carta.suit]);
}

/** Anota o que o menu das trapaças precisa saber da partida, e o fecha se a vez não é do jogador. */
static void registrar_disponibilidade(const Partida *partida)
{
    const Mao *mao = &partida->mao;
    PokerCard livre = { 0, POKER_CLUBS };

    vez_do_jogador_vista = partida->situacao == PARTIDA_VEZ_DO_JOGADOR;
    total_de_cartas_a_vista = 0;

    if (mao->situacao != MAO_VAZIA) {
        cartas_a_vista[total_de_cartas_a_vista++] = mao->cartas[TORNEIO_ASSENTO_JOGADOR][0];
        cartas_a_vista[total_de_cartas_a_vista++] = mao->cartas[TORNEIO_ASSENTO_JOGADOR][1];

        for (size_t i = 0; i < mao->cartas_no_board && total_de_cartas_a_vista < 9; i++)
            cartas_a_vista[total_de_cartas_a_vista++] = mao->board[i];

        cartas_a_vista[total_de_cartas_a_vista++] = partida->cheats.carta_na_manga;
    }

    for (int valor = 2; valor <= 14 && livre.rank == 0; valor++) {
        PokerCard candidata = { valor, POKER_CLUBS };

        if (!carta_esta_a_vista(candidata))
            livre = candidata;
    }

    for (int tipo = PEDIDO_BEBIDA; tipo < PEDIDO_TOTAL; tipo++) {
        PedidoTrapaca pedido = montar_pedido((TipoDePedido)tipo, 0, livre);
        PokerStatus primeiro_erro = POKER_OK;

        trapaca_status[tipo] = partida_pode_trapacear(partida, pedido);
        primeiro_erro = trapaca_status[tipo];

        for (int carta = 0; carta < 2; carta++) {
            pedido.carta_da_mao = carta;
            trapaca_vale_para_a_carta[tipo][carta] = partida_pode_trapacear(partida, pedido) == POKER_OK;
        }

        /* Marcar e a manga valem se servir pelo menos uma das duas cartas. */
        if (tipo == PEDIDO_MARCAR_CARTA || tipo == PEDIDO_MANGA) {
            bool alguma = trapaca_vale_para_a_carta[tipo][0] || trapaca_vale_para_a_carta[tipo][1];

            trapaca_status[tipo] = alguma ? POKER_OK : primeiro_erro;
        }

        if (guia != NULL && tipo != (int)guia->trapaca)
            trapaca_status[tipo] = POKER_ERR_ACTION;
    }

    if (!vez_do_jogador_vista)
        fechar_trapacas();
}

/* ------------------------------------------------------------------------
 * Telas das trapaças, avisos de resultado, roleta e o que a mesa mostra do
 * oponente (expressão e suspeita). Desenhadas no estilo noir de painel.h,
 * por cima da mesa, com as expressões do oponente e o dealer do Matheus.
 * ------------------------------------------------------------------------ */

static const char *NOME_DO_GRUPO[GRUPOS_DE_TRAPACA] = {
    "BATIZAR A BEBIDA", "CÚMPLICE", "ÁS NA MANGA", "SUBORNO DO DEALER", "MARCAR CARTA"
};

static const char *RESUMO_DO_GRUPO[GRUPOS_DE_TRAPACA] = {
    "Embriaga o adversário por 3 mãos.",
    "Conta que mão o adversário tem.",
    "Troca uma carta pela da manga.",
    "Informação ou cartas, por um preço.",
    "Reconheça sua carta na mão dele."
};

static const char *DESCRICAO_DO_GRUPO[GRUPOS_DE_TRAPACA] = {
    "Adultere a bebida do adversário. Se ninguém perceber, ele fica embriagado por 3 mãos: joga pior e desconfia menos de você.",
    "Um cúmplice na plateia espia as cartas do adversário e faz um sinal: você fica sabendo que mão ele tem agora. O preço sobe a cada uso no mesmo nível de blind.",
    "Troque uma carta da sua mão pela carta escondida na manga. A carta que sai fica guardada para a próxima vez.",
    "O dealer trabalha para quem paga: põe uma carta na mesa, te entrega uma carta ou mostra as cartas do adversário.",
    "Marque uma carta da sua mão. Por 5 mãos, se ela cair com o adversário, você reconhece o verso."
};

static const Icone ICONE_DO_GRUPO[GRUPOS_DE_TRAPACA] = {
    ICONE_GARRAFA, ICONE_BINOCULO, ICONE_AS, ICONE_SUBORNO, ICONE_MARCA
};

static const char *NOME_DO_SERVICO[3] = {
    "Pôr uma carta na mesa", "Receber uma carta", "Ver as cartas dele"
};

static const Icone ICONE_DO_SERVICO[3] = { ICONE_CARTA_MESA, ICONE_CARTA_MAO, ICONE_OLHO };

/* Índices por PokerAIStyle: CAUTIOUS, BALANCED, AGGRESSIVE. */
static const char *ARQUIVOS_DOS_ESTILOS[3] = { "medroso", "desconfiado", "agressivo" };

/* Recortes das imagens, em frações da largura e da altura. */
static const Rectangle RETRATO_INTEIRO = { 0.0f, 0.0f, 1.0f, 1.0f };
static const Rectangle DEALER_RECORTE = { 0.25f, 0.0f, 0.5f, 1.0f };
static const Rectangle DEALER_BUSTO = { 0.18f, 0.0f, 0.64f, 1.0f };

/* Boca do cano em dealer_revolver.png, em frações da largura e da altura. */
static const Vector2 BOCA_DO_CANO = { 622.0f / 1754.0f, 564.0f / 897.0f };

static int grupo_no_detalhe = -1;
static double inicio_do_detalhe;
static float risco_mostrado;
static float brilho_das_linhas[GRUPOS_DE_TRAPACA];

static float limitar(float valor, float minimo, float maximo)
{
    return valor < minimo ? minimo : (valor > maximo ? maximo : valor);
}

/** Passo de uma aproximação suave, com a velocidade pedida por segundo. */
static float passo_do_quadro(float velocidade)
{
    return limitar(GetFrameTime() * velocidade, 0.0f, 1.0f);
}

static int indice_do_estilo(PokerAIStyle estilo)
{
    int indice = (int)estilo;

    return indice >= 0 && indice < 3 ? indice : (int)POKER_AI_BALANCED;
}

/** Carrega as três expressões do oponente do confronto, se ainda não estão carregadas. */
static void carregar_retratos(int confronto)
{
    if (confronto == retratos_do_confronto || confronto < 0 || confronto >= TORNEIO_CONFRONTOS)
        return;

    for (int i = 0; i < 3; i++) {
        if (retratos[i].id != 0)
            UnloadTexture(retratos[i]);

        retratos[i] = LoadTexture(TextFormat("assets/images/adversario_%d_%s.png",
                                             confronto + 1, ARQUIVOS_DOS_ESTILOS[i]));
    }

    retratos_do_confronto = confronto;
}

static Texture2D retrato_do_oponente(const Partida *partida, PokerAIStyle estilo)
{
    carregar_retratos(partida->torneio.confronto);
    return retratos[indice_do_estilo(estilo)];
}

/** Largura que um recorte ocupa com a altura pedida, mantendo a proporção. */
static float largura_do_recorte(Texture2D textura, Rectangle janela, float altura)
{
    if (textura.id == 0 || janela.height <= 0.0f)
        return 0.0f;

    return altura * (janela.width * (float)textura.width) / (janela.height * (float)textura.height);
}

/**
 * Desenha um recorte de uma imagem com a altura pedida, mantendo a
 * proporção. A posição é o canto de cima à esquerda; com rotação, a imagem
 * gira em torno do centro de baixo (como alguém balançando na cadeira).
 */
static void desenhar_recorte(Texture2D textura, Rectangle janela, Vector2 posicao, float altura,
                             float rotacao, Color tinta)
{
    Rectangle fonte;
    float largura = largura_do_recorte(textura, janela, altura);
    Vector2 origem = { largura / 2.0f, altura };

    if (largura <= 0.0f)
        return;

    fonte = (Rectangle){ janela.x * (float)textura.width, janela.y * (float)textura.height,
                         janela.width * (float)textura.width, janela.height * (float)textura.height };
    DrawTexturePro(textura, fonte,
                   (Rectangle){ posicao.x + origem.x, posicao.y + origem.y, largura, altura },
                   origem, rotacao, tinta);
}

/** Escurece a mesa por trás das telas por cima dela e bloqueia os cliques na mesa. */
static void escurecer_mesa(float opacidade)
{
    total_de_botoes = 0;
    cursor_sobre_botao = false;
    DrawRectangle(0, 0, LARGURA_TELA, ALTURA_TELA, Fade(BLACK, 0.66f * opacidade));
    painel_vinheta(LARGURA_TELA, ALTURA_TELA, BLACK, 0.8f * opacidade);
}

/** Botão com moldura que também registra o clique. */
static void botao_de_painel(Rectangle area, const char *rotulo, int tamanho, bool principal, bool ativo, int id)
{
    painel_botao(area, rotulo, tamanho, principal, mouse_sobre(area), ativo);

    if (ativo)
        registrar_botao(area, id);
}

/** Índice de SistemaRisco.usos_trapaca de um pedido, ou -1. */
static int indice_de_risco(TipoDePedido tipo)
{
    switch (tipo) {
        case PEDIDO_BEBIDA: return PROB_TRAPACA_SPIKE_DRINK;
        case PEDIDO_CUMPLICE: return PROB_TRAPACA_CUMPLICE;
        case PEDIDO_MARCAR_CARTA: return PROB_TRAPACA_MARCAR_CARTA;
        case PEDIDO_SUBORNO_MESA:
        case PEDIDO_SUBORNO_MAO:
        case PEDIDO_SUBORNO_VER: return PROB_TRAPACA_SUBORNO_DEALER;
        case PEDIDO_MANGA: return PROB_TRAPACA_CARTA_MANGA;
        case PEDIDO_NENHUM:
        case PEDIDO_TOTAL:
            break;
    }

    return -1;
}

static int usos_do_grupo(const Partida *partida, int grupo)
{
    int indice = indice_de_risco(PEDIDO_DO_GRUPO[grupo]);

    return indice >= 0 ? partida->risco.usos_trapaca[indice] : 0;
}

/** Cor de uma chance de ser descoberto: dourada, laranja ou vermelha. */
static Color cor_do_risco(int chance)
{
    if (chance < 20)
        return PAINEL_OURO_VIVO;
    if (chance < 45)
        return (Color){ 222, 126, 54, 255 };
    return PAINEL_VERMELHO_VIVO;
}

/** Bolinhas de uso de uma trapaça neste confronto (até três aparecem). */
static void desenhar_usos(int usos, float x, float y, float opacidade)
{
    for (int i = 0; i < 3; i++) {
        Vector2 centro = { x + (float)i * 14.0f, y };

        if (i < usos)
            DrawCircleV(centro, 4.5f, Fade(PAINEL_OURO_VIVO, opacidade));
        else
            DrawCircleLines((int)centro.x, (int)centro.y, 4.5f, Fade(PAINEL_OURO, 0.7f * opacidade));
    }
}

/** Custo alinhado à direita, com uma ficha na frente; "grátis" se não custa nada. */
static void desenhar_custo(PokerChips custo, float direita, float y, int tamanho, float opacidade)
{
    char texto[32];
    int largura;

    if (custo > 0)
        snprintf(texto, sizeof texto, "%lld", (long long)custo);
    else
        snprintf(texto, sizeof texto, "grátis");

    largura = texto_medir(texto, tamanho);
    texto_desenhar(texto, (int)(direita - (float)largura), (int)y, tamanho, Fade(PAINEL_TEXTO, opacidade));

    if (custo > 0)
        painel_icone(ICONE_FICHA, (Rectangle){ direita - (float)largura - (float)tamanho - 6.0f, y - 1.0f,
                                               (float)tamanho, (float)tamanho },
                     Fade(PAINEL_VERMELHO_VIVO, opacidade));
}

/** Um ponto da imagem (em frações) na tela, onde o recorte foi desenhado. */
static Vector2 ponto_no_recorte(Texture2D textura, Rectangle janela, Vector2 posicao, float altura, Vector2 fracao)
{
    float largura = largura_do_recorte(textura, janela, altura);

    return (Vector2){ posicao.x + (fracao.x - janela.x) / janela.width * largura,
                      posicao.y + (fracao.y - janela.y) / janela.height * altura };
}

/** Texto centralizado na largura de uma área. */
static void texto_no_meio(const char *texto, Rectangle area, float y, int tamanho, Color cor)
{
    texto_desenhar(texto, (int)(area.x + (area.width - (float)texto_medir(texto, tamanho)) / 2.0f), (int)y, tamanho, cor);
}

static int suspeita_media(const Partida *partida);

/**
 * O dealer conforme a chance de ser pego, com os mesmos cortes das cores do
 * risco: calmo abaixo de 20%, desconfiado até 45% e bravo dali para cima.
 */
static Texture2D dealer_pela_suspeita(int chance)
{
    if (chance >= 45 && textura_dealer_bravo.id != 0)
        return textura_dealer_bravo;
    if (chance >= 20 && textura_dealer_desconfiado.id != 0)
        return textura_dealer_desconfiado;
    return textura_dealer;
}

/** O dealer grande à direita, por trás dos painéis das trapaças: vigia a mesa com a cara da suspeita. */
static void desenhar_dealer_ao_fundo(const Partida *partida, float abertura, Color tinta)
{
    Vector2 posicao = { 700.0f + (1.0f - painel_suave(abertura)) * 60.0f, 110.0f };

    desenhar_recorte(dealer_pela_suspeita(suspeita_media(partida)), DEALER_BUSTO, posicao, 610.0f, 0.0f,
                     Fade(tinta, abertura));
    DrawRectangleGradientH(700, 110, 320, 610, Fade(BLACK, 0.8f * abertura), Fade(BLACK, 0.0f));
}

/** Lista das cinco trapaças, à esquerda. */
static void desenhar_lista_de_trapacas(const Partida *partida, float abertura, bool interativa)
{
    float deslize = (1.0f - painel_suave(abertura)) * -50.0f;
    Rectangle painel = { 32.0f + deslize, 80.0f, 476.0f, 584.0f };
    float passo = passo_do_quadro(12.0f);

    painel_desenhar(painel, abertura);
    painel_icone(ICONE_MASCARA, (Rectangle){ painel.x + 22.0f, painel.y + 18.0f, 44.0f, 34.0f },
                 Fade(PAINEL_OURO_VIVO, abertura));
    texto_desenhar("TRAPACEAR", (int)(painel.x + 78.0f), (int)(painel.y + 20.0f), 32, Fade(PAINEL_OURO_VIVO, abertura));
    DrawLineEx((Vector2){ painel.x + 22.0f, painel.y + 64.0f },
               (Vector2){ painel.x + painel.width - 22.0f, painel.y + 64.0f }, 1.0f, Fade(PAINEL_OURO, 0.6f * abertura));

    for (int g = 0; g < GRUPOS_DE_TRAPACA; g++) {
        Rectangle linha = { painel.x + 16.0f, painel.y + 80.0f + (float)g * 92.0f, painel.width - 32.0f, 82.0f };
        Rectangle caixa;
        bool destacado = g == grupo_destacado;
        bool vale = situacao_do_grupo(g) == POKER_OK;
        TipoDePedido pedido = PEDIDO_DO_GRUPO[g];
        char numero[12];

        brilho_das_linhas[g] += ((destacado ? 1.0f : 0.0f) - brilho_das_linhas[g]) * passo;
        linha.x += 6.0f * brilho_das_linhas[g];

        DrawRectangleRec(linha, Fade(PAINEL_FUNDO_CLARO, 0.45f * abertura));
        DrawRectangleRec(linha, Fade(PAINEL_VERMELHO, brilho_das_linhas[g] * abertura));
        DrawRectangleLinesEx(linha, 1.0f, Fade(destacado ? PAINEL_OURO_VIVO : PAINEL_OURO,
                                               (0.35f + 0.55f * brilho_das_linhas[g]) * abertura));

        caixa = (Rectangle){ linha.x + 10.0f, linha.y + 12.0f, 58.0f, 58.0f };
        DrawRectangleLinesEx(caixa, 1.0f, Fade(PAINEL_OURO, 0.5f * abertura));
        painel_icone(ICONE_DO_GRUPO[g], (Rectangle){ caixa.x + 9.0f, caixa.y + 9.0f, 40.0f, 40.0f },
                     Fade(vale ? PAINEL_OURO_VIVO : PAINEL_TEXTO_SUAVE, abertura));

        snprintf(numero, sizeof numero, "%d", g + 1);
        texto_desenhar(numero, (int)(caixa.x + 3.0f), (int)(caixa.y + 2.0f), 12, Fade(PAINEL_TEXTO_SUAVE, abertura));
        texto_desenhar(NOME_DO_GRUPO[g], (int)(linha.x + 82.0f), (int)(linha.y + 16.0f), 21,
                       Fade(vale ? PAINEL_TEXTO : PAINEL_TEXTO_SUAVE, abertura));
        texto_desenhar(RESUMO_DO_GRUPO[g], (int)(linha.x + 82.0f), (int)(linha.y + 48.0f), 15,
                       Fade(PAINEL_TEXTO_SUAVE, abertura));

        desenhar_custo(partida_custo_da_trapaca(partida, pedido), linha.x + linha.width - 14.0f,
                       linha.y + 14.0f, 20, abertura);
        desenhar_usos(usos_do_grupo(partida, g), linha.x + linha.width - 42.0f, linha.y + 60.0f, abertura);

        if (!vale)
            DrawRectangleRec(linha, Fade(BLACK, 0.35f * abertura));

        if (interativa)
            registrar_botao(linha, BOTAO_TRAPACA + g);
    }

    texto_desenhar("1 a 5 ou setas escolhem    ENTER usa    ESC fecha", (int)(painel.x + 22.0f),
                   (int)(painel.y + painel.height - 32.0f), 15, Fade(PAINEL_TEXTO_SUAVE, abertura));
}

/** Rótulo e valor de uma medida do detalhe (custo ou risco). */
static void desenhar_medida(const char *rotulo, const char *valor, float x, float y, Color cor, float opacidade)
{
    texto_desenhar(rotulo, (int)x, (int)y, 15, Fade(PAINEL_TEXTO_SUAVE, opacidade));
    texto_desenhar(valor, (int)x, (int)(y + 22.0f), 30, Fade(cor, opacidade));
}

/** Painel do meio: o que a trapaça destacada faz, quanto custa e o risco. */
static void desenhar_detalhe(const Partida *partida, float abertura, bool servicos_interativos)
{
    float deslize = (1.0f - painel_suave(abertura)) * 50.0f;
    Rectangle painel = { 528.0f + deslize, 80.0f, 430.0f, 584.0f };
    int g = grupo_destacado;
    bool suborno = g == GRUPO_SUBORNO;
    TipoDePedido tipo = suborno ? SERVICOS_DO_SUBORNO[servico_destacado] : PEDIDO_DO_GRUPO[g];
    PokerStatus status = suborno && servicos_interativos ? trapaca_status[tipo] : situacao_do_grupo(g);
    int chance = partida_chance_de_descoberta(partida, tipo);
    float x = painel.x + 24.0f;
    float largura = painel.width - 48.0f;
    float y;
    float conteudo;
    Rectangle caixa = { x, painel.y + 22.0f, 70.0f, 70.0f };
    char texto[TAMANHO_LINHA];
    const char *motivo;

    if (g != grupo_no_detalhe) {
        grupo_no_detalhe = g;
        inicio_do_detalhe = GetTime();
    }

    conteudo = painel_suave(painel_progresso(inicio_do_detalhe, 0.2)) * abertura;
    risco_mostrado += ((float)chance - risco_mostrado) * passo_do_quadro(7.0f);

    painel_desenhar(painel, abertura);
    painel_moldura(caixa, PAINEL_OURO, conteudo);
    painel_icone(ICONE_DO_GRUPO[g], (Rectangle){ caixa.x + 10.0f, caixa.y + 10.0f, 50.0f, 50.0f },
                 Fade(PAINEL_OURO_VIVO, conteudo));
    texto_desenhar(NOME_DO_GRUPO[g], (int)(x + 88.0f), (int)(painel.y + 32.0f), 23, Fade(PAINEL_TEXTO, conteudo));
    texto_desenhar(RESUMO_DO_GRUPO[g], (int)(x + 88.0f), (int)(painel.y + 66.0f), 15, Fade(PAINEL_TEXTO_SUAVE, conteudo));

    y = painel.y + 114.0f;
    y += (float)painel_texto_quebrado(DESCRICAO_DO_GRUPO[g], (Rectangle){ x, y, largura, 120.0f }, 17,
                                      Fade(PAINEL_TEXTO, conteudo));
    y += 8.0f;
    DrawLineEx((Vector2){ x, y }, (Vector2){ x + largura, y }, 1.0f, Fade(PAINEL_OURO, 0.5f * conteudo));
    y += 14.0f;

    if (suborno) {
        for (int i = 0; i < 3; i++) {
            Rectangle linha = { x, y + (float)i * 52.0f, largura, 46.0f };
            TipoDePedido servico = SERVICOS_DO_SUBORNO[i];
            bool vale = trapaca_status[servico] == POKER_OK;
            bool destacado = servicos_interativos && i == servico_destacado;
            char rotulo[48];

            if (destacado)
                DrawRectangleRec(linha, Fade(PAINEL_VERMELHO, conteudo));

            DrawRectangleLinesEx(linha, 1.0f, Fade(destacado ? PAINEL_OURO_VIVO : PAINEL_OURO,
                                                   (destacado ? 0.9f : 0.35f) * conteudo));
            painel_icone(ICONE_DO_SERVICO[i], (Rectangle){ linha.x + 8.0f, linha.y + 7.0f, 32.0f, 32.0f },
                         Fade(vale ? PAINEL_OURO_VIVO : PAINEL_TEXTO_SUAVE, conteudo));
            snprintf(rotulo, sizeof rotulo, "%d  %s", i + 1, NOME_DO_SERVICO[i]);
            texto_desenhar(rotulo, (int)(linha.x + 50.0f), (int)(linha.y + 15.0f), 17,
                           Fade(vale ? PAINEL_TEXTO : PAINEL_TEXTO_SUAVE, conteudo));
            desenhar_custo(partida_custo_da_trapaca(partida, servico), linha.x + linha.width - 10.0f,
                           linha.y + 14.0f, 18, conteudo);

            if (servicos_interativos && vale)
                registrar_botao(linha, BOTAO_OPCAO_DO_SUBORNO + i);
        }

        y += 3.0f * 52.0f + 2.0f;
        snprintf(texto, sizeof texto, "Risco de o dealer não aceitar: %d%%", PARTIDA_CHANCE_DO_DEALER_RECUSAR);
        texto_desenhar(texto, (int)x, (int)y, 16, Fade(PAINEL_TEXTO_SUAVE, conteudo));
        y += 26.0f;
        snprintf(texto, sizeof texto, "RISCO DE SER DESCOBERTO: %d%%", chance);
        texto_desenhar(texto, (int)x, (int)y, 15, Fade(cor_do_risco(chance), conteudo));
        y += 22.0f;
    } else {
        PokerChips custo = partida_custo_da_trapaca(partida, tipo);

        if (custo > 0)
            snprintf(texto, sizeof texto, "%lld", (long long)custo);
        else
            snprintf(texto, sizeof texto, "grátis");

        desenhar_medida("CUSTO", texto, x, y, PAINEL_TEXTO, conteudo);
        snprintf(texto, sizeof texto, "%d%%", chance);
        desenhar_medida("RISCO DE SER DESCOBERTO", texto, x + largura * 0.42f, y, cor_do_risco(chance), conteudo);
        y += 62.0f;
    }

    painel_barra((Rectangle){ x, y, largura, 12.0f }, risco_mostrado / 100.0f, 0, cor_do_risco(chance));
    y += 26.0f;

    texto[0] = '\0';
    switch ((GrupoDeTrapaca)g) {
        case GRUPO_BEBIDA:
            if (partida->cheats.maos_embriagado > 0)
                snprintf(texto, sizeof texto, "Ele já está embriagado por mais %d mão(s).",
                         partida->cheats.maos_embriagado);
            else
                snprintf(texto, sizeof texto, "Ele está sóbrio e atento.");
            break;

        case GRUPO_CUMPLICE:
            snprintf(texto, sizeof texto, "Usos neste confronto: %d.", usos_do_grupo(partida, g));
            break;

        case GRUPO_MANGA: {
            char carta[32];

            nome_da_carta(partida->cheats.carta_na_manga, carta, sizeof carta);
            snprintf(texto, sizeof texto, "Na manga agora: %s.", carta);
            cartas_desenhar_frente(partida->cheats.carta_na_manga, false,
                                   (Rectangle){ x + largura - 70.0f, y - 6.0f, 70.0f, 98.0f });
            break;
        }

        case GRUPO_MARCAR: {
            int marcas = 0;

            for (int i = 0; i < 5; i++)
                marcas += partida->cheats.turnos_marcacao[i] > 0 ? 1 : 0;

            snprintf(texto, sizeof texto, "Cartas marcadas valendo: %d.", marcas);
            cartas_desenhar_verso(true, (Rectangle){ x + largura - 70.0f, y - 6.0f, 70.0f, 98.0f });
            break;
        }

        case GRUPO_SUBORNO:
        case GRUPOS_DE_TRAPACA:
            break;
    }

    if (texto[0] != '\0')
        painel_texto_quebrado(texto, (Rectangle){ x, y, largura - 90.0f, 60.0f }, 16, Fade(PAINEL_TEXTO_SUAVE, conteudo));

    motivo = aviso_das_trapacas != NULL ? aviso_das_trapacas
           : (status != POKER_OK ? motivo_da_trapaca(status) : NULL);

    if (motivo != NULL)
        texto_desenhar(motivo, (int)x, (int)(painel.y + painel.height - 108.0f), 17, PAINEL_VERMELHO_VIVO);

    botao_de_painel((Rectangle){ x, painel.y + painel.height - 78.0f, largura, 54.0f },
                    suborno ? (servicos_interativos ? "PEDIR ESTE SERVIÇO" : "ESCOLHER SERVIÇO") : "USAR",
                    22, true, status == POKER_OK, BOTAO_USAR);
}

/** Tela de escolha da carta da mão, para marcar ou trocar pela da manga. */
static void desenhar_carta_da_mao(const Partida *partida, float abertura)
{
    Rectangle painel = { 220.0f, 90.0f, 840.0f, 548.0f };
    bool manga = trapaca_em_andamento == PEDIDO_MANGA;
    float pulso = 0.5f + 0.5f * sinf((float)GetTime() * 4.0f);

    painel_desenhar(painel, abertura);
    painel_icone(manga ? ICONE_AS : ICONE_MARCA, (Rectangle){ painel.x + 26.0f, painel.y + 22.0f, 54.0f, 54.0f },
                 Fade(PAINEL_OURO_VIVO, abertura));
    texto_desenhar(manga ? "ÁS NA MANGA" : "MARCAR CARTA", (int)(painel.x + 96.0f), (int)(painel.y + 26.0f), 30,
                   Fade(PAINEL_OURO_VIVO, abertura));
    texto_desenhar(manga ? "Qual carta da sua mão vai para a manga?" : "Qual carta da sua mão você marca?",
                   (int)(painel.x + 96.0f), (int)(painel.y + 62.0f), 18, Fade(PAINEL_TEXTO, abertura));

    for (int i = 0; i < 2; i++) {
        PokerCard carta = partida->mao.cartas[TORNEIO_ASSENTO_JOGADOR][i];
        bool vale = trapaca_vale_para_a_carta[trapaca_em_andamento][i];
        bool destacada = i == carta_destacada;
        Rectangle area = { (manga ? 310.0f : 400.0f) + (float)i * 230.0f, destacada ? 190.0f : 202.0f, 170.0f, 238.0f };
        Rectangle clique = { area.x - 14.0f, 180.0f, area.width + 28.0f, area.height + 72.0f };
        char rotulo[48];

        if (destacada && vale)
            DrawRectangleLinesEx((Rectangle){ area.x - 7.0f, area.y - 7.0f, area.width + 14.0f, area.height + 14.0f },
                                 3.0f, Fade(PAINEL_OURO_VIVO, (0.55f + 0.45f * pulso) * abertura));

        cartas_desenhar_frente(carta, is_card_marked(&partida->cheats, carta), area);

        if (!vale)
            DrawRectangleRec(area, Fade(BLACK, 0.55f));

        snprintf(rotulo, sizeof rotulo, "%d%s", i + 1, vale ? "" : "  (já marcada)");
        texto_desenhar(rotulo, (int)(area.x + (area.width - (float)texto_medir(rotulo, 22)) / 2.0f),
                       (int)(area.y + area.height + 16.0f), 22, vale ? PAINEL_OURO_VIVO : PAINEL_TEXTO_SUAVE);
        registrar_botao(clique, BOTAO_CARTA_DA_MAO + i);
    }

    if (manga) {
        Rectangle na_manga = { 830.0f, 202.0f, 170.0f, 238.0f };
        float meio = 812.0f;

        DrawLineEx((Vector2){ meio - 46.0f, 320.0f }, (Vector2){ meio - 6.0f, 320.0f }, 3.0f, PAINEL_OURO_VIVO);
        DrawTriangle((Vector2){ meio, 320.0f }, (Vector2){ meio - 12.0f, 312.0f }, (Vector2){ meio - 12.0f, 328.0f },
                     PAINEL_OURO_VIVO);
        cartas_desenhar_frente(partida->cheats.carta_na_manga, false, na_manga);
        texto_desenhar("NA MANGA", (int)(na_manga.x + (na_manga.width - (float)texto_medir("NA MANGA", 22)) / 2.0f),
                       (int)(na_manga.y + na_manga.height + 16.0f), 22, PAINEL_OURO);
    }

    if (aviso_das_trapacas != NULL)
        texto_desenhar(aviso_das_trapacas, (int)(painel.x + 30.0f), (int)(painel.y + painel.height - 124.0f), 18,
                       PAINEL_VERMELHO_VIVO);

    texto_desenhar("1, 2 ou setas e ENTER    ESC volta", (int)(painel.x + 30.0f),
                   (int)(painel.y + painel.height - 66.0f), 16, PAINEL_TEXTO_SUAVE);
    botao_de_painel((Rectangle){ painel.x + painel.width - 470.0f, painel.y + painel.height - 84.0f, 200.0f, 52.0f },
                    "VOLTAR", 20, false, true, BOTAO_VOLTAR_DAS_TRAPACAS);
    botao_de_painel((Rectangle){ painel.x + painel.width - 256.0f, painel.y + painel.height - 84.0f, 230.0f, 52.0f },
                    "ESCOLHER", 22, true, trapaca_vale_para_a_carta[trapaca_em_andamento][carta_destacada],
                    BOTAO_USAR);
}

/** Grade com as 52 cartas, para pedir uma ao dealer. */
static void desenhar_grade(float abertura)
{
    Rectangle painel = { 120.0f, 56.0f, 1040.0f, 616.0f };
    bool na_mesa = trapaca_em_andamento == PEDIDO_SUBORNO_MESA;
    float x0 = painel.x + (painel.width - (13.0f * 62.0f + 12.0f * 8.0f)) / 2.0f;
    float y0 = painel.y + 116.0f;
    PokerCard cursor = { valor_do_seletor, (PokerSuit)naipe_do_seletor };
    char nome[48];
    char linha[TAMANHO_LINHA];

    painel_desenhar(painel, abertura);
    painel_icone(na_mesa ? ICONE_CARTA_MESA : ICONE_CARTA_MAO,
                 (Rectangle){ painel.x + 26.0f, painel.y + 20.0f, 50.0f, 50.0f }, Fade(PAINEL_OURO_VIVO, abertura));
    texto_desenhar(na_mesa ? "SUBORNO: CARTA NA MESA" : "SUBORNO: CARTA NA SUA MÃO", (int)(painel.x + 92.0f),
                   (int)(painel.y + 22.0f), 28, Fade(PAINEL_OURO_VIVO, abertura));
    texto_desenhar(na_mesa ? "O dealer põe a carta escolhida como a primeira da próxima rua."
                           : "O dealer te entrega a carta escolhida na próxima mão.",
                   (int)(painel.x + 92.0f), (int)(painel.y + 58.0f), 17, Fade(PAINEL_TEXTO, abertura));

    for (int linha_da_grade = 0; linha_da_grade < 4; linha_da_grade++) {
        int naipe = 3 - linha_da_grade;

        for (int valor = 2; valor <= 14; valor++) {
            PokerCard carta = { valor, (PokerSuit)naipe };
            int posicao = linha_da_grade * 13 + (valor - 2);
            bool no_cursor = valor == valor_do_seletor && naipe == naipe_do_seletor;
            bool visivel = carta_esta_a_vista(carta);
            Rectangle area = { x0 + (float)(valor - 2) * 70.0f, y0 + (float)linha_da_grade * 97.0f, 62.0f, 87.0f };

            if (no_cursor) {
                area.y -= 6.0f;
                DrawRectangleRec((Rectangle){ area.x - 4.0f, area.y - 4.0f, area.width + 8.0f, area.height + 8.0f },
                                 visivel ? PAINEL_TEXTO_SUAVE : PAINEL_OURO_VIVO);
            }

            cartas_desenhar_frente(carta, false, area);

            if (visivel)
                DrawRectangleRec(area, Fade(BLACK, 0.62f));
            else
                registrar_botao(area, BOTAO_GRADE + posicao);
        }
    }

    nome_da_carta(cursor, nome, sizeof nome);
    snprintf(linha, sizeof linha, "%s%s", nome, carta_esta_a_vista(cursor) ? "  (você já vê esta carta)" : "");
    texto_desenhar(linha, (int)x0, (int)(y0 + 4.0f * 97.0f + 6.0f), 24,
                   carta_esta_a_vista(cursor) ? PAINEL_TEXTO_SUAVE : PAINEL_TEXTO);

    if (aviso_das_trapacas != NULL)
        texto_desenhar(aviso_das_trapacas, (int)x0, (int)(y0 + 4.0f * 97.0f + 40.0f), 17, PAINEL_VERMELHO_VIVO);

    texto_desenhar("Setas ou mouse escolhem    ENTER pede    ESC volta", (int)x0,
                   (int)(painel.y + painel.height - 46.0f), 16, PAINEL_TEXTO_SUAVE);
    botao_de_painel((Rectangle){ painel.x + painel.width - 470.0f, painel.y + painel.height - 70.0f, 200.0f, 50.0f },
                    "VOLTAR", 20, false, true, BOTAO_VOLTAR_DAS_TRAPACAS);
    botao_de_painel((Rectangle){ painel.x + painel.width - 256.0f, painel.y + painel.height - 70.0f, 230.0f, 50.0f },
                    "PEDIR ESTA CARTA", 20, true, !carta_esta_a_vista(cursor), BOTAO_USAR);
}

/** Descreve o pedido que está esperando o CONTINUAR. */
static void descrever_pedido(const Partida *partida, char *saida, size_t tamanho)
{
    char carta[32];
    char outra[32];
    PokerCard da_mao = partida->mao.cartas[TORNEIO_ASSENTO_JOGADOR][pedido_em_espera.carta_da_mao == 1 ? 1 : 0];

    switch (pedido_em_espera.tipo) {
        case PEDIDO_BEBIDA:
            snprintf(saida, tamanho, "Batizar a bebida do adversário.");
            return;

        case PEDIDO_CUMPLICE:
            snprintf(saida, tamanho, "Pedir ao cúmplice que espie a mão dele.");
            return;

        case PEDIDO_MARCAR_CARTA:
            nome_da_carta(da_mao, carta, sizeof carta);
            snprintf(saida, tamanho, "Marcar carta: %s.", carta);
            return;

        case PEDIDO_MANGA:
            nome_da_carta(da_mao, carta, sizeof carta);
            nome_da_carta(partida->cheats.carta_na_manga, outra, sizeof outra);
            snprintf(saida, tamanho, "Manga: trocar %s por %s.", carta, outra);
            return;

        case PEDIDO_SUBORNO_MESA:
            nome_da_carta(pedido_em_espera.carta, carta, sizeof carta);
            snprintf(saida, tamanho, "Dealer: pôr %s na mesa.", carta);
            return;

        case PEDIDO_SUBORNO_MAO:
            nome_da_carta(pedido_em_espera.carta, carta, sizeof carta);
            snprintf(saida, tamanho, "Dealer: te entregar %s na próxima mão.", carta);
            return;

        case PEDIDO_SUBORNO_VER:
            snprintf(saida, tamanho, "Pagar o dealer para mostrar as cartas do adversário.");
            return;

        case PEDIDO_NENHUM:
        case PEDIDO_TOTAL:
            break;
    }

    snprintf(saida, tamanho, "Trapaça.");
}

/** Frase da tela de risco, conforme a chance de ser descoberto. */
static const char *frase_do_risco(int chance)
{
    if (chance < 15)
        return "Ninguém está olhando. Por enquanto.";
    if (chance < 30)
        return "O oponente percebeu uma movimentação estranha.";
    if (chance < 50)
        return "Ele está de olho nas suas mãos.";
    return "Ele já desconfia de você. Pense bem.";
}

/** Tela de SUSPEITA antes de cada trapaça: a chance de ser pego, CONTINUAR e RECUAR. */
static void desenhar_risco(const Partida *partida, float abertura)
{
    Rectangle painel = { 70.0f, 120.0f, 660.0f, 480.0f };
    TipoDePedido tipo = pedido_em_espera.tipo;
    int chance = partida_chance_de_descoberta(partida, tipo);
    float enchimento = painel_suave(painel_progresso(inicio_da_tela, 0.9)) * (float)chance;
    float pulso = 0.5f + 0.5f * sinf((float)GetTime() * 5.0f);
    PokerChips custo = partida_custo_da_trapaca(partida, tipo);
    float x = painel.x + 30.0f;
    float y = painel.y + 26.0f;
    char texto[TAMANHO_LINHA];
    int balas = partida->risco.balas_roleta;

    painel_vinheta(LARGURA_TELA, ALTURA_TELA, (Color){ 130, 0, 0, 255 },
                   (0.45f + (chance >= 45 ? 0.3f * pulso : 0.0f)) * abertura);
    desenhar_recorte(dealer_pela_suspeita(chance), DEALER_BUSTO, (Vector2){ 640.0f, 90.0f }, 630.0f, 0.0f,
                     Fade((Color){ 255, 92, 92, 255 }, abertura));
    DrawRectangleGradientH(640, 90, 260, 630, Fade(BLACK, 0.7f * abertura), Fade(BLACK, 0.0f));

    painel_desenhar(painel, abertura);
    painel_icone(ICONE_AVISO, (Rectangle){ x, y, 60.0f, 60.0f }, Fade(PAINEL_VERMELHO_VIVO, abertura));
    texto_desenhar("SUSPEITA", (int)(x + 80.0f), (int)(y + 8.0f), 44, Fade(PAINEL_VERMELHO_VIVO, abertura));
    y += 84.0f;

    y += (float)painel_texto_quebrado(frase_do_risco(chance), (Rectangle){ x, y, painel.width - 60.0f, 60.0f },
                                      22, Fade(PAINEL_TEXTO, abertura));
    descrever_pedido(partida, texto, sizeof texto);
    y += (float)painel_texto_quebrado(texto, (Rectangle){ x, y + 4.0f, painel.width - 60.0f, 50.0f }, 17,
                                      Fade(PAINEL_TEXTO_SUAVE, abertura));
    y += 22.0f;

    texto_desenhar("CHANCE DE SER DESCOBERTO", (int)x, (int)y, 16, Fade(PAINEL_TEXTO_SUAVE, abertura));
    y += 26.0f;
    painel_barra((Rectangle){ x, y, painel.width - 190.0f, 28.0f }, enchimento / 100.0f, 0, cor_do_risco(chance));
    snprintf(texto, sizeof texto, "%d%%", (int)(enchimento + 0.5f));
    texto_desenhar(texto, (int)(painel.x + painel.width - 140.0f), (int)(y - 4.0f), 36, cor_do_risco(chance));
    y += 48.0f;

    if (tipo == PEDIDO_SUBORNO_MESA || tipo == PEDIDO_SUBORNO_MAO || tipo == PEDIDO_SUBORNO_VER) {
        snprintf(texto, sizeof texto, "Chance de o dealer não aceitar: %d%% (ele fica com o dinheiro).",
                 PARTIDA_CHANCE_DO_DEALER_RECUSAR);
        texto_desenhar(texto, (int)x, (int)y, 16, Fade(PAINEL_TEXTO_SUAVE, abertura));
        y += 24.0f;
    }

    snprintf(texto, sizeof texto, "Se for pego: roleta russa com %d bala%s no tambor.", balas, balas == 1 ? "" : "s");
    texto_desenhar(texto, (int)x, (int)y, 16, Fade(PAINEL_TEXTO_SUAVE, abertura));
    y += 24.0f;

    if (custo > 0) {
        snprintf(texto, sizeof texto, "Custo: %lld fichas, pagas na hora.", (long long)custo);
        texto_desenhar(texto, (int)x, (int)y, 16, Fade(PAINEL_TEXTO_SUAVE, abertura));
    }

    texto_desenhar("ENTER continua    ESC recua", (int)x, (int)(painel.y + painel.height - 108.0f), 16, PAINEL_TEXTO_SUAVE);
    botao_de_painel((Rectangle){ x, painel.y + painel.height - 80.0f, 280.0f, 56.0f }, "CONTINUAR", 24, false, true,
                    BOTAO_CONTINUAR_TRAPACA);
    botao_de_painel((Rectangle){ painel.x + painel.width - 310.0f, painel.y + painel.height - 80.0f, 280.0f, 56.0f },
                    "RECUAR", 24, true, true, BOTAO_RECUAR);
}

static void desenhar_trapacas(const Partida *partida)
{
    float abertura;
    float tela;
    Color tinta = { 196, 186, 176, 255 };

    if (tela_de_trapacas == TRAPACAS_FECHADAS)
        return;

    abertura = painel_progresso(inicio_das_trapacas, 0.3);
    tela = painel_suave(painel_progresso(inicio_da_tela, 0.25));
    escurecer_mesa(abertura);

    switch (tela_de_trapacas) {
        case TRAPACAS_MENU:
            desenhar_dealer_ao_fundo(partida, abertura, tinta);
            desenhar_lista_de_trapacas(partida, abertura, true);
            desenhar_detalhe(partida, abertura, false);
            break;

        case TRAPACAS_SUBORNO:
            desenhar_dealer_ao_fundo(partida, 1.0f, tinta);
            desenhar_lista_de_trapacas(partida, 1.0f, false);
            DrawRectangle(32, 80, 476, 584, Fade(BLACK, 0.4f));
            desenhar_detalhe(partida, 1.0f, true);
            texto_desenhar("1 a 3 ou setas escolhem o serviço    ESC volta", 560, 676, 15, PAINEL_TEXTO_SUAVE);
            break;

        case TRAPACAS_CARTA_DA_MAO:
            desenhar_carta_da_mao(partida, tela);
            break;

        case TRAPACAS_ESCOLHER_CARTA:
            desenhar_grade(tela);
            break;

        case TRAPACAS_RISCO:
            desenhar_risco(partida, tela);
            break;

        case TRAPACAS_FECHADAS:
            break;
    }
}

/** Botão de fechar dos avisos, centralizado no painel. */
static void botao_do_aviso(Rectangle painel, const char *rotulo, bool principal)
{
    float largura = (float)texto_medir_negrito(rotulo, 22) + 80.0f;

    botao_de_painel((Rectangle){ painel.x + (painel.width - largura) / 2.0f, painel.y + painel.height - 78.0f,
                                 largura, 54.0f }, rotulo, 22, principal, true, BOTAO_FECHAR_AVISO);
}

static void desenhar_aviso_do_cumplice(float abertura)
{
    Rectangle painel = { 300.0f, 96.0f, 680.0f, 520.0f };
    float subida = (1.0f - painel_suave(painel_progresso(inicio_do_aviso + 0.25, 0.5))) * 50.0f;
    char texto[TAMANHO_LINHA];
    int largura_titulo = texto_medir("INFORMAÇÃO DO CÚMPLICE", 28);

    painel_desenhar(painel, abertura);
    painel_icone(ICONE_BINOCULO, (Rectangle){ painel.x + (painel.width - (float)largura_titulo) / 2.0f - 58.0f,
                                              painel.y + 22.0f, 44.0f, 40.0f }, Fade(PAINEL_OURO_VIVO, abertura));
    texto_desenhar("INFORMAÇÃO DO CÚMPLICE", (int)(painel.x + (painel.width - (float)largura_titulo) / 2.0f),
                   (int)(painel.y + 28.0f), 28, Fade(PAINEL_OURO_VIVO, abertura));

    for (int i = 0; i < 2; i++)
        cartas_desenhar_verso(marcou_carta_do_adversario[i],
                              (Rectangle){ 512.0f + (float)i * 136.0f, 186.0f, 120.0f, 168.0f });

    if (aviso_tem_categoria)
        snprintf(texto, sizeof texto, "O cúmplice fez o sinal combinado. Com as cartas que estão na mesa, ele tem: %s.",
                 poker_category_name(aviso_categoria));
    else
        snprintf(texto, sizeof texto, "O cúmplice não conseguiu ver a mão dele.");

    painel_papel((Rectangle){ 380.0f, 390.0f + subida, 520.0f, 104.0f }, texto, 19);
    botao_do_aviso(painel, "CONTINUAR", false);
}

static void desenhar_aviso_das_cartas(float abertura)
{
    Rectangle painel = { 200.0f, 92.0f, 880.0f, 528.0f };
    char texto[TAMANHO_LINHA];
    char carta0[32];
    char carta1[32];

    painel_desenhar(painel, abertura);
    desenhar_recorte(textura_dealer, DEALER_RECORTE, (Vector2){ painel.x + 20.0f, painel.y + 70.0f }, 340.0f, 0.0f,
                     Fade(WHITE, abertura));
    texto_desenhar("O DEALER MOSTROU AS CARTAS", (int)(painel.x + 360.0f), (int)(painel.y + 30.0f), 26,
                   Fade(PAINEL_OURO_VIVO, abertura));

    for (int i = 0; i < 2; i++) {
        float t = painel_progresso(inicio_do_aviso + 0.3 + 0.35 * (double)i, 0.45);
        float escala = fabsf(cosf(3.14159265f * t));
        Rectangle area = { painel.x + 380.0f + (float)i * 190.0f, painel.y + 96.0f, 150.0f, 210.0f };

        if (escala < 0.03f)
            escala = 0.03f;

        area.x += area.width * (1.0f - escala) / 2.0f;
        area.width *= escala;

        if (t >= 0.5f)
            cartas_desenhar_frente(aviso_cartas[i], false, area);
        else
            cartas_desenhar_verso(false, area);
    }

    nome_da_carta(aviso_cartas[0], carta0, sizeof carta0);
    nome_da_carta(aviso_cartas[1], carta1, sizeof carta1);
    snprintf(texto, sizeof texto, "O adversário tem %s e %s.", carta0, carta1);
    painel_papel((Rectangle){ painel.x + 380.0f, painel.y + 336.0f, 440.0f, 70.0f }, texto, 19);
    botao_do_aviso(painel, "CONTINUAR", false);
}

static void desenhar_aviso_da_bebida(const Partida *partida, float abertura)
{
    Rectangle painel = { 640.0f, 160.0f, 560.0f, 400.0f };
    float balanco = sinf((float)GetTime() * 1.7f) * 4.0f;

    desenhar_recorte(retrato_do_oponente(partida, partida->ia.style), RETRATO_INTEIRO,
                     (Vector2){ 90.0f, 70.0f }, 640.0f, balanco, Fade((Color){ 255, 222, 196, 255 }, abertura));
    painel_desenhar(painel, abertura);
    painel_icone(ICONE_GARRAFA, (Rectangle){ painel.x + 28.0f, painel.y + 24.0f, 56.0f, 56.0f },
                 Fade(PAINEL_OURO_VIVO, abertura));
    texto_desenhar("BEBIDA BATIZADA", (int)(painel.x + 100.0f), (int)(painel.y + 36.0f), 32, Fade(PAINEL_OURO_VIVO, abertura));
    painel_papel((Rectangle){ painel.x + 30.0f, painel.y + 116.0f, painel.width - 60.0f, 120.0f },
                 "Ele bebeu sem perceber. Pelas próximas 3 mãos ele joga pior e desconfia menos de você.", 20);
    botao_do_aviso(painel, "CONTINUAR", false);
}

static void desenhar_aviso_descoberto(const Partida *partida, float abertura)
{
    float t = painel_progresso(inicio_do_aviso, 0.7);
    float tremor = (1.0f - t) * 12.0f * sinf((float)GetTime() * 70.0f);
    Rectangle painel = { 70.0f + tremor, 170.0f, 560.0f, 380.0f };

    DrawRectangle(0, 0, LARGURA_TELA, ALTURA_TELA, Fade((Color){ 190, 0, 0, 255 }, 0.55f * (1.0f - t)));
    painel_vinheta(LARGURA_TELA, ALTURA_TELA, (Color){ 140, 0, 0, 255 }, 0.8f * abertura);
    desenhar_recorte(textura_dealer_revolver, DEALER_BUSTO, (Vector2){ 600.0f + tremor, 60.0f }, 660.0f, 0.0f,
                     Fade((Color){ 255, 96, 96, 255 }, abertura));
    DrawRectangleGradientH(600, 60, 200, 660, Fade(BLACK, 0.6f * abertura), Fade(BLACK, 0.0f));

    painel_desenhar(painel, abertura);
    texto_desenhar("DESCOBERTO!", (int)(painel.x + 30.0f), (int)(painel.y + 34.0f), 58, PAINEL_VERMELHO_VIVO);
    texto_desenhar("O dealer viu tudo.", (int)(painel.x + 32.0f), (int)(painel.y + 120.0f), 28, PAINEL_TEXTO);
    texto_desenhar("Agora quem decide é o tambor.", (int)(painel.x + 32.0f), (int)(painel.y + 162.0f), 22, PAINEL_TEXTO_SUAVE);
    painel_tambor((Vector2){ painel.x + painel.width - 90.0f, painel.y + 190.0f }, 52.0f, partida->risco.balas_roleta,
                  (float)GetTime() * 0.6f);
    botao_do_aviso(painel, "ENCARAR A ROLETA", true);
}

/** O dealer com o revólver apontado, à direita: é ele quem atira. Devolve onde fica a boca do cano. */
static Vector2 desenhar_dealer_armado(float deslocamento, Color tinta)
{
    Vector2 posicao = { 600.0f + deslocamento, 60.0f };
    float altura = 660.0f;

    desenhar_recorte(textura_dealer_revolver, DEALER_BUSTO, posicao, altura, 0.0f, tinta);
    DrawRectangleGradientH(600, 60, 220, 660, Fade(BLACK, 0.7f * (float)tinta.a / 255.0f), Fade(BLACK, 0.0f));
    return ponto_no_recorte(textura_dealer_revolver, DEALER_BUSTO, posicao, altura, BOCA_DO_CANO);
}

static void desenhar_aviso_da_roleta(float abertura)
{
    Rectangle painel = { 70.0f, 140.0f, 560.0f, 460.0f };
    Vector2 tambor = { painel.x + painel.width / 2.0f, painel.y + 150.0f };
    float t = painel_progresso(inicio_do_aviso, ROLETA_GIRO);
    float giro = (1.0f - painel_suave(t)) * 14.0f;
    float depois = painel_progresso(inicio_do_aviso + ROLETA_GIRO, 0.5);
    float entrada = painel_progresso(inicio_do_aviso + ROLETA_BALA_ENTRA, ROLETA_BALA_DURA);
    bool bala_nova = aviso_balas > aviso_balas_antes;
    bool revelado = t >= 1.0f;
    float tremor = revelado && aviso_morreu ? (1.0f - depois) * 16.0f * sinf((float)GetTime() * 80.0f) : 0.0f;
    Vector2 boca = desenhar_dealer_armado(tremor, Fade(WHITE, abertura));
    char texto[TAMANHO_LINHA];

    if (revelado && aviso_morreu)
        painel_clarao(boca, 80.0f + 60.0f * depois, 1.0f - depois);

    if (revelado && !aviso_morreu) {
        float subida = painel_suave(depois) * 30.0f;
        Color tinta = Fade(PAINEL_TEXTO, 1.0f - 0.6f * depois);

        texto_desenhar("click", (int)(boca.x + 50.0f), (int)(boca.y - 64.0f - subida), 34, tinta);
        DrawLineEx((Vector2){ boca.x + 30.0f, boca.y - 30.0f }, (Vector2){ boca.x + 46.0f, boca.y - 44.0f }, 3.0f, tinta);
        DrawLineEx((Vector2){ boca.x + 36.0f, boca.y - 12.0f }, (Vector2){ boca.x + 56.0f, boca.y - 16.0f }, 3.0f, tinta);
        DrawLineEx((Vector2){ boca.x + 22.0f, boca.y - 40.0f }, (Vector2){ boca.x + 28.0f, boca.y - 60.0f }, 3.0f, tinta);
    }

    painel_desenhar(painel, abertura);

    /* O tambor gira com as balas de antes; quem sobrevive ganha a bala nova só depois do click. */
    painel_tambor(tambor, 100.0f, aviso_balas_antes, giro);

    if (revelado && bala_nova)
        painel_bala_entrando(tambor, 100.0f, aviso_balas_antes, entrada);

    if (!revelado) {
        texto_no_meio("O dealer puxa o gatilho...", painel, painel.y + 290.0f, 24, PAINEL_TEXTO_SUAVE);
        return;
    }

    if (aviso_morreu) {
        texto_no_meio("BANG.", painel, painel.y + 276.0f, 64, PAINEL_VERMELHO_VIVO);
        texto_no_meio("Você morreu.", painel, painel.y + 348.0f, 26, PAINEL_TEXTO);
    } else {
        texto_no_meio("CLICK.", painel, painel.y + 276.0f, 64, PAINEL_OURO_VIVO);
        snprintf(texto, sizeof texto, "Você sobreviveu. Agora são %d balas.", aviso_balas);
        texto_no_meio(texto, painel, painel.y + 348.0f, 20, Fade(PAINEL_TEXTO, bala_nova ? entrada : 1.0f));
    }

    /* Quem sobreviveu só segue depois de ver a bala nova no tambor. */
    if (!bala_nova || entrada >= 1.0f)
        botao_do_aviso(painel, "CONTINUAR", aviso_morreu);

    /* O tiro clareia a tela inteira por um instante. */
    if (aviso_morreu)
        DrawRectangle(0, 0, LARGURA_TELA, ALTURA_TELA, Fade((Color){ 255, 236, 214, 255 }, 0.75f * (1.0f - depois)));
}

/** O aviso aberto por uma trapaça ou pela roleta, por cima de tudo. */
static void desenhar_aviso(const Partida *partida)
{
    float abertura;

    if (aviso_aberto == AVISO_NENHUM)
        return;

    /* A roleta abre de uma vez por cima do painel de espera, que já deixava a mesa escura e o
     * dealer na tela: abrir aos poucos faria a mesa piscar no gatilho. */
    abertura = aviso_aberto == AVISO_ROLETA ? 1.0f : painel_suave(painel_progresso(inicio_do_aviso, 0.35));
    escurecer_mesa(abertura);

    switch (aviso_aberto) {
        case AVISO_CUMPLICE:
            desenhar_aviso_do_cumplice(abertura);
            break;

        case AVISO_CARTAS_VISTAS:
            desenhar_aviso_das_cartas(abertura);
            break;

        case AVISO_BEBIDA:
            desenhar_aviso_da_bebida(partida, abertura);
            break;

        case AVISO_DESCOBERTO:
            desenhar_aviso_descoberto(partida, abertura);
            break;

        case AVISO_ROLETA:
            desenhar_aviso_da_roleta(abertura);
            break;

        case AVISO_NENHUM:
            break;
    }
}

/** Painel da roleta russa, esperando o gatilho. */
static void desenhar_roleta(const Partida *partida)
{
    Rectangle painel = { 70.0f, 170.0f, 560.0f, 400.0f };
    int balas = partida->risco.balas_roleta;
    float x = painel.x + 250.0f;
    char texto[TAMANHO_LINHA];

    escurecer_mesa(1.0f);
    desenhar_dealer_armado(0.0f, (Color){ 236, 224, 214, 255 });

    painel_desenhar(painel, 1.0f);
    texto_desenhar("ROLETA RUSSA", (int)(painel.x + 28.0f), (int)(painel.y + 24.0f), 32, PAINEL_VERMELHO_VIVO);
    painel_tambor((Vector2){ painel.x + 125.0f, painel.y + 196.0f }, 92.0f, balas, 0.0f);

    texto_desenhar(partida->roleta_motivo == ROLETA_DESCOBERTO ? "O dealer te pegou." : "Você faliu.",
                   (int)x, (int)(painel.y + 92.0f), 22, PAINEL_TEXTO);
    snprintf(texto, sizeof texto, "%d bala%s em 6 câmaras.", balas, balas == 1 ? "" : "s");
    texto_desenhar(texto, (int)x, (int)(painel.y + 128.0f), 20, PAINEL_TEXTO_SUAVE);
    snprintf(texto, sizeof texto, "Chance de morrer: %d%%", balas * 100 / 6);
    texto_desenhar(texto, (int)x, (int)(painel.y + 158.0f), 20, cor_do_risco(balas * 100 / 6));

    if (partida->roleta_motivo == ROLETA_FALENCIA) {
        snprintf(texto, sizeof texto, "Se sobreviver, volta com %lld fichas.",
                 (long long)(torneio_fichas_iniciais_adversario(partida->torneio.confronto) / 2));
        texto_desenhar(texto, (int)x, (int)(painel.y + 188.0f), 18, PAINEL_TEXTO_SUAVE);
    }

    texto_desenhar("O dealer aponta. ENTER e ele atira.", (int)x, (int)(painel.y + 222.0f), 17, PAINEL_TEXTO_SUAVE);
    botao_de_painel((Rectangle){ x - 30.0f, painel.y + painel.height - 84.0f, 300.0f, 56.0f }, "ENCARAR O CANO", 22,
                    true, true, BOTAO_CONTINUAR);
}

/** Retratos nas laterais da mesa; o adversário acompanha o confronto e o estilo da IA. */
static void desenhar_personagens_na_mesa(const Partida *partida)
{
    desenhar_recorte(textura_protagonista, RETRATO_INTEIRO,
                     (Vector2){ -70.0f, 280.0f }, 330.0f, 0.0f, WHITE);
    desenhar_recorte(retrato_do_oponente(partida, partida->ia.style), RETRATO_INTEIRO,
                     (Vector2){ 975.0f, 280.0f }, 330.0f, 0.0f, WHITE);
}

/** Desenha o valor com N0.png a N9.png, centralizado e ajustado à área. */
static void desenhar_valor_em_png(PokerChips valor, Rectangle area)
{
    char digitos[32];
    int quantidade;
    float altura = area.height;
    float largura_digito;
    float espacamento = 2.0f;
    float largura_total;
    float x;

    snprintf(digitos, sizeof digitos, "%lld", (long long)valor);
    quantidade = (int)strlen(digitos);

    for (int i = 0; i < quantidade; i++) {
        int indice = digitos[i] - '0';
        if (indice < 0 || indice > 9 || textura_numeros[indice].id == 0) {
            texto_no_meio(digitos, area, area.y, 28, PAINEL_OURO_VIVO);
            return;
        }
    }

    largura_digito = altura * (float)textura_numeros[0].width / (float)textura_numeros[0].height;
    largura_total = (float)quantidade * largura_digito + (float)(quantidade - 1) * espacamento;
    if (largura_total > area.width) {
        float escala = area.width / largura_total;
        largura_digito *= escala;
        altura *= escala;
        espacamento *= escala;
        largura_total = area.width;
    }

    x = area.x + (area.width - largura_total) / 2.0f;
    for (int i = 0; i < quantidade; i++) {
        Texture2D numero = textura_numeros[digitos[i] - '0'];
        DrawTexturePro(numero, (Rectangle){ 0.0f, 0.0f, (float)numero.width, (float)numero.height },
                       (Rectangle){ x, area.y + (area.height - altura) / 2.0f, largura_digito, altura },
                       (Vector2){ 0.0f, 0.0f }, 0.0f, WHITE);
        x += largura_digito + espacamento;
    }
}

static void desenhar_contador(Rectangle area, const char *rotulo, PokerChips valor)
{
    painel_desenhar(area, 0.95f);
    texto_no_meio(rotulo, area, area.y + 5.0f, 15, PAINEL_TEXTO_SUAVE);
    desenhar_valor_em_png(valor, (Rectangle){ area.x + 10.0f, area.y + 24.0f,
                                              area.width - 20.0f, area.height - 28.0f });
}

/** Média das chances de ser descoberto agora, nas cinco trapaças. */
static int suspeita_media(const Partida *partida)
{
    int soma = 0;

    for (int g = 0; g < GRUPOS_DE_TRAPACA; g++) {
        int chance = partida_chance_de_descoberta(partida, PEDIDO_DO_GRUPO[g]);

        soma += chance > 0 ? chance : 0;
    }

    return soma / GRUPOS_DE_TRAPACA;
}

/** Suspeita no canto de baixo da mesa: só o rótulo e a barra, como nos mockups. */
static void desenhar_suspeita_na_mesa(const Partida *partida)
{
    texto_desenhar("SUSPEITA", (int)AREA_DA_SUSPEITA.x, (int)AREA_DA_SUSPEITA.y, 16, PAINEL_OURO);
    painel_barra((Rectangle){ AREA_DA_SUSPEITA.x, AREA_DA_SUSPEITA.y + 22.0f, AREA_DA_SUSPEITA.width, 12.0f },
                 (float)suspeita_media(partida) / 100.0f, 5, PAINEL_VERMELHO_VIVO);
}

/** Recado curto no alto da mesa, que some sozinho. */
static void desenhar_recado(void)
{
    float idade = (float)(GetTime() - inicio_do_recado);
    float opacidade;
    float largura;
    Rectangle area;

    if (idade < 0.0f || idade > 3.4f)
        return;

    opacidade = idade < 0.25f ? idade / 0.25f : (idade > 2.8f ? (3.4f - idade) / 0.6f : 1.0f);
    largura = (float)texto_medir(texto_do_recado, 18) + 90.0f;
    area = (Rectangle){ ((float)LARGURA_TELA - largura) / 2.0f, 552.0f, largura, 46.0f };

    painel_desenhar(area, opacidade);
    painel_icone(icone_do_recado, (Rectangle){ area.x + 14.0f, area.y + 8.0f, 30.0f, 30.0f },
                 Fade(PAINEL_OURO_VIVO, opacidade));
    texto_desenhar(texto_do_recado, (int)(area.x + 58.0f), (int)(area.y + 14.0f), 18, Fade(PAINEL_TEXTO, opacidade));
}

/** Revela a mão do adversário somente após um showdown e as animações da mesa. */
static bool adversario_mostra_as_cartas(const Mao *mao)
{
    bool terminou = mao->situacao == MAO_ENCERRADA || mao->situacao == MAO_REGISTRADA;
    return terminou && mao->resultado.showdown && !animacoes_ativas();
}

/** Onde fica a carta i do board, de 0 (a primeira do flop) a 4 (o river). */
static Rectangle area_da_carta_do_board(int i)
{
    return (Rectangle){ 375.0f + (float)i * 108.0f, 249.0f, 94.0f, 132.0f };
}

/** Diz se a carta forma a combinação de quem venceu o showdown (das duas mãos, num empate). */
static bool carta_faz_parte_da_vitoria(const Mao *mao, PokerCard carta)
{
    const PokerResult *resultado = &mao->resultado;

    return ((resultado->winners & 1u) != 0u && resultado_carta_na_combinacao(&resultado->value[0], carta)) ||
           ((resultado->winners & 2u) != 0u && resultado_carta_na_combinacao(&resultado->value[1], carta));
}

/**
 * No showdown, emoldura em ouro as cartas da combinação vencedora e escurece as demais,
 * por cima da carta já desenhada: as cartas em si não mudam.
 */
static void destacar_carta_do_showdown(const Mao *mao, PokerCard carta, Rectangle area)
{
    if (carta_faz_parte_da_vitoria(mao, carta)) {
        float pulso = 0.5f + 0.5f * sinf((float)GetTime() * 3.0f);

        DrawRectangleRoundedLinesEx((Rectangle){ area.x - 3.0f, area.y - 3.0f, area.width + 6.0f, area.height + 6.0f },
                                    0.07f, 6, 3.0f, Fade(PAINEL_OURO_VIVO, 0.8f + 0.2f * pulso));
        DrawRectangleRoundedLinesEx((Rectangle){ area.x - 5.5f, area.y - 5.5f, area.width + 11.0f, area.height + 11.0f },
                                    0.07f, 6, 1.5f, Fade(PAINEL_OURO_VIVO, 0.2f + 0.2f * pulso));
    } else {
        DrawRectangleRounded(area, 0.07f, 6, Fade(BLACK, 0.5f));
    }
}

/** As imagens das cartas ocupam a mesa; o adversário revela as suas no showdown. */
static void desenhar_cartas_da_mesa(const Partida *partida)
{
    const Mao *mao = &partida->mao;
    bool revelar_adversario = adversario_mostra_as_cartas(mao);
    int frentes = animacoes_board_frentes();
    int versos = animacoes_board_versos();
    float virada = animacoes_board_virada();

    if (mao->situacao == MAO_VAZIA)
        return;

    for (int i = 0; i < frentes + versos && (size_t)i < mao->cartas_no_board; i++) {
        PokerCard carta = mao->board[i];
        Rectangle area = area_da_carta_do_board(i);
        bool mostrar_frente = i < frentes || virada >= 0.5f;

        if (i >= frentes && virada >= 0.0f) {
            float escala = virada < 0.5f ? 1.0f - 2.0f * virada : 2.0f * virada - 1.0f;
            if (escala < 0.02f)
                escala = 0.02f;
            area.x += area.width * (1.0f - escala) / 2.0f;
            area.width *= escala;
        }

        if (mostrar_frente)
            cartas_desenhar_frente(carta, is_card_marked(&partida->cheats, carta), area);
        else
            cartas_desenhar_verso(false, area);

        if (revelar_adversario && mostrar_frente)
            destacar_carta_do_showdown(mao, carta, area);
    }

    for (int i = 0; i < 2; i++) {
        PokerCard carta = mao->cartas[TORNEIO_ASSENTO_JOGADOR][i];

        cartas_desenhar_frente(carta, is_card_marked(&partida->cheats, carta), AREAS_DO_JOGADOR[i]);

        if (revelar_adversario) {
            PokerCard do_adversario = mao->cartas[TORNEIO_ASSENTO_ADVERSARIO][i];

            destacar_carta_do_showdown(mao, carta, AREAS_DO_JOGADOR[i]);
            cartas_desenhar_frente(do_adversario, marcou_carta_do_adversario[i], AREAS_DO_ADVERSARIO[i]);
            destacar_carta_do_showdown(mao, do_adversario, AREAS_DO_ADVERSARIO[i]);
        } else if (adversario_recebeu_cartas) {
            cartas_desenhar_verso(marcou_carta_do_adversario[i], AREAS_DO_ADVERSARIO[i]);

            if (marcou_carta_do_adversario[i] && tela_de_trapacas == TRAPACAS_FECHADAS &&
                mouse_sobre(AREAS_DO_ADVERSARIO[i]))
                cursor_sobre_botao = true;
        }
    }
}

/**
 * A melhor combinação de cinco cartas que o jogador tem agora, com o nome dela, no vão
 * entre as duas mãos. Quem escolhe as cinco é o avaliador de mãos e quem as organiza,
 * da maior para a menor, é o Insertion Sort da lista encadeada (mao_melhor_combinacao).
 */
static void desenhar_melhor_mao(const Partida *partida)
{
    const Mao *mao = &partida->mao;
    PokerCard melhores[5];
    PokerHandValue valor;
    char nome[RESULTADO_TEXTO_MAXIMO];
    Rectangle area = AREA_DA_MELHOR_MAO;

    /* Só a partir do flop, e nunca antes de as cartas virarem na mesa. */
    if (mao->cartas_no_board < 3 || animacoes_ativas() ||
        animacoes_board_frentes() < (int)mao->cartas_no_board)
        return;

    if (!mao_melhor_combinacao(mao, TORNEIO_ASSENTO_JOGADOR, melhores, &valor))
        return;

    desenhar_texto_centralizado("MELHOR MÃO ATUAL", (int)area.y, 14, PAINEL_OURO);

    for (int i = 0; i < 5; i++)
        cartas_desenhar_indice(melhores[i], (Rectangle){ area.x + (float)i * 35.0f, area.y + 20.0f, 32.0f, 58.0f });

    resultado_nome_da_combinacao(&valor, nome, sizeof nome);
    desenhar_texto_centralizado(nome, (int)area.y + 84, 14, PAINEL_TEXTO);
}

/**
 * O resultado do showdown no alto da mesa, sem tela nova: quem venceu, a combinação de cada
 * um e o motivo (a categoria mais forte ou, num empate de combinação, a carta que desempata,
 * como o kicker). Só aparece quando as cartas do adversário já foram reveladas; se alguém
 * desistiu, nada é mostrado do adversário. No tutorial, quem conta o resultado é a caixa do
 * guia, que fica nesse mesmo lugar.
 */
static void desenhar_resultado_do_showdown(const Partida *partida)
{
    const Mao *mao = &partida->mao;
    const PokerResult *resultado = &mao->resultado;
    const PokerHandValue *vencedora = resultado->winners == 2u ? &resultado->value[1] : &resultado->value[0];
    const PokerHandValue *perdedora = resultado->winners == 2u ? &resultado->value[0] : &resultado->value[1];
    Rectangle area = { 260.0f, 36.0f, 760.0f, 96.0f };
    char titulo[RESULTADO_TEXTO_MAXIMO];
    char sua[RESULTADO_TEXTO_MAXIMO];
    char dele[RESULTADO_TEXTO_MAXIMO];
    char combinacoes[3 * RESULTADO_TEXTO_MAXIMO];
    char motivo[RESULTADO_TEXTO_MAXIMO];

    if (guia != NULL || !adversario_mostra_as_cartas(mao))
        return;

    if (resultado->winners == 1u)
        snprintf(titulo, sizeof titulo, "VOCÊ VENCEU O POTE DE %lld", (long long)resultado->contested);
    else if (resultado->winners == 2u)
        snprintf(titulo, sizeof titulo, "O ADVERSÁRIO VENCEU O POTE DE %lld", (long long)resultado->contested);
    else
        snprintf(titulo, sizeof titulo, "EMPATE: POTE DE %lld DIVIDIDO", (long long)resultado->contested);

    resultado_nome_da_combinacao(&resultado->value[TORNEIO_ASSENTO_JOGADOR], sua, sizeof sua);
    resultado_nome_da_combinacao(&resultado->value[TORNEIO_ASSENTO_ADVERSARIO], dele, sizeof dele);
    snprintf(combinacoes, sizeof combinacoes, "Você: %s     Adversário: %s", sua, dele);
    resultado_motivo_da_vitoria(vencedora, perdedora, motivo, sizeof motivo);

    painel_desenhar(area, 1.0f);
    desenhar_texto_centralizado(titulo, (int)area.y + 12, 22, PAINEL_OURO_VIVO);
    desenhar_texto_centralizado(combinacoes, (int)area.y + 44, 16, PAINEL_TEXTO);
    desenhar_texto_centralizado(motivo, (int)area.y + 68, 14, PAINEL_TEXTO_SUAVE);
}

static void desenhar_carta_ampliada(void)
{
    if (carta_marcada_ampliada < 0)
        return;

    /* O clique no fundo fecha a ampliação sem acionar os botões da mesa. */
    total_de_botoes = 0;
    cursor_sobre_botao = false;
    DrawRectangle(0, 0, LARGURA_TELA, ALTURA_TELA, (Color){ 0, 0, 0, 226 });
    desenhar_texto_centralizado("CARTA MARCADA", 112, 30, COR_OURO);
    cartas_desenhar_frente(cartas_do_adversario[carta_marcada_ampliada], true,
                          (Rectangle){ 530.0f, 192.0f, 220.0f, 309.0f });
    desenhar_texto_centralizado("Clique ou pressione ESC para fechar", 535, 20, COR_TEXTO);
}

/* ------------------------------------------------------------------------
 * Cartilha das mãos: as nove categorias do motor, da mais forte para a mais
 * fraca, cada uma com um exemplo de cinco cartas, o desempate e a chance de
 * sair com sete cartas. Abre pelo botão MÃOS ou pela tecla M, por cima da
 * mesa, e segura a partida enquanto está aberta.
 * ------------------------------------------------------------------------ */

/**
 * Uma mão da cartilha. As primeiras cartas_da_mao do exemplo formam a mão; as
 * outras só desempatam e aparecem apagadas. A chance é a de a melhor mão de 5
 * entre 7 cartas ao acaso (as 2 do jogador e as 5 da mesa) ser desta
 * categoria, contada com poker_evaluate nas 133.784.560 combinações de 7.
 */
typedef struct {
    const char *nome;
    const char *resumo;
    const char *descricao;
    const char *desempate;
    const char *chance;
    PokerCard exemplo[5];
    int cartas_da_mao;
} MaoDaCartilha;

static const MaoDaCartilha MAOS_DA_CARTILHA[MAOS_NA_CARTILHA] = {
    { "Straight flush", "Sequência do mesmo naipe",
      "Cinco cartas de valores seguidos, todas do mesmo naipe. A maior de todas, do 10 ao Ás, "
      "é o royal flush.",
      "Ganha a que termina na carta mais alta.",
      "0,03%",
      { { 5, POKER_HEARTS }, { 6, POKER_HEARTS }, { 7, POKER_HEARTS }, { 8, POKER_HEARTS }, { 9, POKER_HEARTS } },
      5 },
    { "Quadra", "Quatro cartas do mesmo valor",
      "Quatro cartas do mesmo valor, uma de cada naipe, e uma quinta carta qualquer.",
      "Ganha a quadra mais alta. Se a quadra for a mesma (ela está na mesa), decide a quinta carta.",
      "0,17%",
      { { 9, POKER_CLUBS }, { 9, POKER_DIAMONDS }, { 9, POKER_HEARTS }, { 9, POKER_SPADES }, { 13, POKER_SPADES } },
      4 },
    { "Full house", "Uma trinca e um par",
      "Três cartas de um valor e duas de outro: uma trinca e um par na mesma mão.",
      "Ganha a trinca mais alta. Se ela for a mesma, ganha o par mais alto.",
      "2,6%",
      { { 12, POKER_SPADES }, { 12, POKER_HEARTS }, { 12, POKER_DIAMONDS }, { 7, POKER_CLUBS }, { 7, POKER_HEARTS } },
      5 },
    { "Flush", "Cinco cartas do mesmo naipe",
      "Cinco cartas do mesmo naipe, fora de sequência. Se elas estiverem em sequência, a mão vira "
      "straight flush.",
      "Compara a carta mais alta de cada um; se der igual, a segunda, e assim até a quinta.",
      "3,0%",
      { { 13, POKER_DIAMONDS }, { 11, POKER_DIAMONDS }, { 8, POKER_DIAMONDS }, { 5, POKER_DIAMONDS },
        { 2, POKER_DIAMONDS } },
      5 },
    { "Sequência", "Cinco valores seguidos",
      "Cinco cartas de valores seguidos, de naipes misturados. O Ás pode ser a mais alta (10 J Q K A) "
      "ou a mais baixa (A 2 3 4 5).",
      "Ganha a que termina na carta mais alta. A do Ás baixo (A 2 3 4 5) é a menor de todas.",
      "4,6%",
      { { 6, POKER_CLUBS }, { 7, POKER_DIAMONDS }, { 8, POKER_SPADES }, { 9, POKER_HEARTS }, { 10, POKER_CLUBS } },
      5 },
    { "Trinca", "Três cartas do mesmo valor",
      "Três cartas do mesmo valor e duas outras que não formam par.",
      "Ganha a trinca mais alta; depois decidem as outras duas cartas, da maior para a menor.",
      "4,8%",
      { { 8, POKER_SPADES }, { 8, POKER_HEARTS }, { 8, POKER_CLUBS }, { 14, POKER_DIAMONDS }, { 4, POKER_SPADES } },
      3 },
    { "Dois pares", "Dois pares diferentes",
      "Duas cartas de um valor, duas de outro e uma quinta carta de um terceiro valor.",
      "Ganha o par mais alto; depois, o segundo par; por fim, a quinta carta.",
      "23,5%",
      { { 11, POKER_HEARTS }, { 11, POKER_CLUBS }, { 4, POKER_SPADES }, { 4, POKER_DIAMONDS }, { 14, POKER_CLUBS } },
      4 },
    { "Um par", "Duas cartas do mesmo valor",
      "Duas cartas do mesmo valor e três outras sem combinação.",
      "Ganha o par mais alto; depois decidem as outras três cartas, da maior para a menor.",
      "43,8%",
      { { 10, POKER_SPADES }, { 10, POKER_HEARTS }, { 13, POKER_CLUBS }, { 7, POKER_DIAMONDS }, { 3, POKER_SPADES } },
      2 },
    { "Carta alta", "Nenhuma combinação",
      "Nenhuma das combinações acima. A mão vale pela carta mais alta.",
      "Compara a carta mais alta de cada um; se der igual, a segunda, e assim até a quinta.",
      "17,4%",
      { { 14, POKER_SPADES }, { 11, POKER_DIAMONDS }, { 8, POKER_CLUBS }, { 6, POKER_HEARTS }, { 2, POKER_SPADES } },
      1 }
};

/**
 * A categoria da melhor mão do jogador com as cartas que ele já vê: antes do
 * flop só as duas dele (par ou carta alta), depois com as da mesa. Não conta
 * enquanto as cartas ainda estão sendo dadas ou viradas.
 *
 * @return false se ele não tem mão para mostrar agora.
 */
static bool categoria_da_mao_do_jogador(const Partida *partida, PokerCategory *categoria)
{
    const Mao *mao = &partida->mao;
    const PokerCard *suas = mao->cartas[TORNEIO_ASSENTO_JOGADOR];
    PokerHandValue valor;

    if (mao->situacao == MAO_VAZIA || animacoes_ativas() ||
        animacoes_board_frentes() < (int)mao->cartas_no_board)
        return false;

    if (mao->cartas_no_board < 3) {
        *categoria = suas[0].rank == suas[1].rank ? POKER_ONE_PAIR : POKER_HIGH_CARD;
        return true;
    }

    if (poker_evaluate_holdem(suas, mao->board, mao->cartas_no_board, &valor) != POKER_OK)
        return false;

    *categoria = valor.category;
    return true;
}

/** Indica se a linha da cartilha é a da mão que o jogador tem agora. */
static bool linha_da_mao_do_jogador(int linha)
{
    return jogador_tem_mao && linha == (int)POKER_STRAIGHT_FLUSH - (int)categoria_do_jogador_vista;
}

/** Etiqueta dourada "SUA MÃO", com o canto de cima à esquerda em (x, y). */
static void desenhar_etiqueta_da_sua_mao(float x, float y, float opacidade)
{
    const char *texto = "SUA MÃO";
    Rectangle etiqueta = { x, y, (float)texto_medir(texto, 12) + 14.0f, 20.0f };

    DrawRectangleRec(etiqueta, Fade(PAINEL_OURO_VIVO, opacidade));
    texto_desenhar(texto, (int)(x + 7.0f), (int)(y + 4.0f), 12, Fade(PAINEL_FUNDO, opacidade));
}

/** Texto alinhado à direita, terminando em x = direita. */
static void texto_a_direita(const char *texto, float direita, float y, int tamanho, Color cor)
{
    texto_desenhar(texto, (int)(direita - (float)texto_medir(texto, tamanho)), (int)y, tamanho, cor);
}

/** Lista das nove mãos, à esquerda, com o exemplo de cada uma em cartas pequenas. */
static void desenhar_lista_de_maos(float abertura)
{
    float deslize = (1.0f - painel_suave(abertura)) * -50.0f;
    Rectangle painel = { CARTILHA_LISTA.x + deslize, CARTILHA_LISTA.y, CARTILHA_LISTA.width, CARTILHA_LISTA.height };
    float passo = passo_do_quadro(12.0f);

    painel_desenhar(painel, abertura);
    texto_desenhar("MÃOS DO PÔQUER", (int)(painel.x + 22.0f), (int)(painel.y + 18.0f), 30, Fade(PAINEL_OURO_VIVO, abertura));
    texto_desenhar("Da mais forte para a mais fraca", (int)(painel.x + 22.0f), (int)(painel.y + 54.0f), 15,
                   Fade(PAINEL_TEXTO_SUAVE, abertura));
    DrawLineEx((Vector2){ painel.x + 22.0f, painel.y + 80.0f },
               (Vector2){ painel.x + painel.width - 22.0f, painel.y + 80.0f }, 1.0f, Fade(PAINEL_OURO, 0.6f * abertura));

    for (int i = 0; i < MAOS_NA_CARTILHA; i++) {
        const MaoDaCartilha *mao = &MAOS_DA_CARTILHA[i];
        Rectangle linha = { painel.x + 16.0f, painel.y + 92.0f + (float)i * 56.0f, painel.width - 32.0f, 52.0f };
        bool destacada = i == mao_destacada;
        float cartas_x;
        char numero[4];

        brilho_das_maos[i] += ((destacada ? 1.0f : 0.0f) - brilho_das_maos[i]) * passo;
        linha.x += 6.0f * brilho_das_maos[i];
        cartas_x = linha.x + linha.width - 10.0f - (5.0f * 26.0f + 4.0f * 3.0f);

        DrawRectangleRec(linha, Fade(PAINEL_FUNDO_CLARO, 0.45f * abertura));
        DrawRectangleRec(linha, Fade(PAINEL_VERMELHO, brilho_das_maos[i] * abertura));
        DrawRectangleLinesEx(linha, 1.0f, Fade(destacada ? PAINEL_OURO_VIVO : PAINEL_OURO,
                                               (0.35f + 0.55f * brilho_das_maos[i]) * abertura));

        snprintf(numero, sizeof numero, "%d", i + 1);
        texto_desenhar(numero, (int)(linha.x + 14.0f), (int)(linha.y + 16.0f), 20, Fade(PAINEL_OURO, abertura));
        texto_desenhar(mao->nome, (int)(linha.x + 44.0f), (int)(linha.y + 8.0f), 20, Fade(PAINEL_TEXTO, abertura));
        texto_desenhar(mao->resumo, (int)(linha.x + 44.0f), (int)(linha.y + 32.0f), 14, Fade(PAINEL_TEXTO_SUAVE, abertura));

        if (linha_da_mao_do_jogador(i))
            desenhar_etiqueta_da_sua_mao(linha.x + 56.0f + (float)texto_medir(mao->nome, 20), linha.y + 8.0f, abertura);

        for (int c = 0; c < 5; c++) {
            Rectangle carta = { cartas_x + (float)c * 29.0f, linha.y + 4.0f, 26.0f, 44.0f };

            cartas_desenhar_indice(mao->exemplo[c], carta);
            DrawRectangleRec(carta, Fade(BLACK, c >= mao->cartas_da_mao ? 0.5f : 0.0f));
            DrawRectangleRec(carta, Fade(PAINEL_FUNDO, 1.0f - abertura));
        }

        registrar_botao(linha, BOTAO_MAO_DA_CARTILHA + i);
    }

    texto_desenhar("1 a 9 ou setas escolhem    M ou ESC fecha", (int)(painel.x + 22.0f),
                   (int)(painel.y + painel.height - 32.0f), 15, Fade(PAINEL_TEXTO_SUAVE, abertura));
}

/** Painel da direita: o exemplo grande da mão destacada, o que ela é, o desempate e a chance. */
static void desenhar_detalhe_da_mao(float abertura)
{
    float deslize = (1.0f - painel_suave(abertura)) * 50.0f;
    Rectangle painel = { CARTILHA_DETALHE.x + deslize, CARTILHA_DETALHE.y, CARTILHA_DETALHE.width,
                         CARTILHA_DETALHE.height };
    const MaoDaCartilha *mao = &MAOS_DA_CARTILHA[mao_destacada];
    float x = painel.x + 28.0f;
    float largura = painel.width - 56.0f;
    float cartas_x = x + (largura - (5.0f * 96.0f + 4.0f * 16.0f)) / 2.0f;
    float conteudo;
    float y;
    char posicao[32];

    if (mao_destacada != mao_no_detalhe) {
        mao_no_detalhe = mao_destacada;
        inicio_da_mao_no_detalhe = GetTime();
    }

    conteudo = painel_suave(painel_progresso(inicio_da_mao_no_detalhe, 0.2)) * abertura;

    if (mao_destacada == 0)
        snprintf(posicao, sizeof posicao, "A MAIS FORTE");
    else if (mao_destacada == MAOS_NA_CARTILHA - 1)
        snprintf(posicao, sizeof posicao, "A MAIS FRACA");
    else
        snprintf(posicao, sizeof posicao, "%dª MAIS FORTE", mao_destacada + 1);

    painel_desenhar(painel, abertura);
    texto_desenhar(posicao, (int)x, (int)(painel.y + 24.0f), 15, Fade(PAINEL_TEXTO_SUAVE, conteudo));
    texto_desenhar(mao->nome, (int)x, (int)(painel.y + 44.0f), 32, Fade(PAINEL_OURO_VIVO, conteudo));

    if (linha_da_mao_do_jogador(mao_destacada))
        desenhar_etiqueta_da_sua_mao(x + (float)texto_medir(mao->nome, 32) + 14.0f, painel.y + 52.0f, conteudo);

    texto_a_direita("CHANCE COM 7 CARTAS", x + largura, painel.y + 24.0f, 15, Fade(PAINEL_TEXTO_SUAVE, conteudo));
    texto_a_direita(mao->chance, x + largura, painel.y + 46.0f, 30, Fade(PAINEL_TEXTO, conteudo));

    for (int c = 0; c < 5; c++) {
        Rectangle carta = { cartas_x + (float)c * 112.0f, painel.y + 96.0f, 96.0f, 135.0f };

        cartas_desenhar_frente(mao->exemplo[c], false, carta);
        DrawRectangleRec(carta, Fade(BLACK, c >= mao->cartas_da_mao ? 0.55f : 0.0f));
        DrawRectangleRec(carta, Fade(PAINEL_FUNDO, 1.0f - conteudo));
    }

    if (mao->cartas_da_mao < 5) {
        float inicio = cartas_x + (float)mao->cartas_da_mao * 112.0f;
        float fim = cartas_x + 4.0f * 112.0f + 96.0f;

        texto_no_meio(mao->cartas_da_mao == 4 ? "só desempata" : "só desempatam",
                      (Rectangle){ inicio, 0.0f, fim - inicio, 0.0f }, painel.y + 240.0f, 14,
                      Fade(PAINEL_TEXTO_SUAVE, conteudo));
    }

    y = painel.y + 268.0f;
    y += (float)painel_texto_quebrado(mao->descricao, (Rectangle){ x, y, largura, 80.0f }, 18,
                                      Fade(PAINEL_TEXTO, conteudo));
    y += 10.0f;
    DrawLineEx((Vector2){ x, y }, (Vector2){ x + largura, y }, 1.0f, Fade(PAINEL_OURO, 0.5f * conteudo));
    y += 14.0f;
    texto_desenhar("DESEMPATE", (int)x, (int)y, 15, Fade(PAINEL_TEXTO_SUAVE, conteudo));
    y += 22.0f;
    painel_texto_quebrado(mao->desempate, (Rectangle){ x, y, largura, 60.0f }, 17, Fade(PAINEL_TEXTO, conteudo));

    painel_texto_quebrado("Vale a melhor combinação de 5 cartas entre as suas 2 e as 5 da mesa. O naipe "
                          "nunca desempata: mãos iguais dividem o pote.",
                          (Rectangle){ x, painel.y + painel.height - 128.0f, largura, 44.0f }, 15,
                          Fade(PAINEL_TEXTO_SUAVE, abertura));
    botao_de_painel((Rectangle){ x, painel.y + painel.height - 78.0f, largura, 54.0f }, "VOLTAR À MESA", 22, false,
                    true, BOTAO_FECHAR_CARTILHA);
}

/** A cartilha por cima da mesa escurecida, quando está aberta. */
static void desenhar_cartilha(void)
{
    float abertura;

    if (!cartilha_aberta)
        return;

    abertura = painel_progresso(inicio_da_cartilha, 0.3);
    escurecer_mesa(abertura);
    desenhar_lista_de_maos(abertura);
    desenhar_detalhe_da_mao(abertura);
}

/* ------------------------------------------------------------------------
 * Guia do tutorial: a caixa com o texto do passo, o escuro em volta do que
 * ele mostra e a moldura no que o jogador precisa clicar. O roteiro vem de
 * core/tutorial.h; aqui só se desenha o passo recebido.
 * ------------------------------------------------------------------------ */

#define AREAS_ACESAS_MAXIMAS 3

/* As partes da mesa que o passo deixa claras, e quanto do resto já escureceu. */
static Rectangle areas_acesas[AREAS_ACESAS_MAXIMAS];
static int total_de_areas_acesas;
static float escuro_do_guia;

void interface_mesa_guiar(const TutorialPasso *passo, int numero, int total)
{
    guia = passo;
    guia_numero = numero;
    guia_total = total;

    if (passo == NULL) {
        guia_a_vista = NULL;
        escuro_do_guia = 0.0f;
    }
}

/**
 * Decide se a caixa do passo aparece neste quadro. Ela espera a vez do
 * adversário, as animações e os avisos, porque fala de como a mesa fica depois
 * deles.
 */
static void atualizar_guia(const Partida *partida)
{
    const TutorialPasso *antes = guia_a_vista;
    bool espera = partida->situacao == PARTIDA_VEZ_DO_ADVERSARIO || animacoes_ativas() ||
                  aviso_aberto != AVISO_NENHUM;

    guia_a_vista = espera ? NULL : guia;

    if (guia_a_vista != NULL && guia_a_vista != antes) {
        inicio_do_passo = GetTime();

        if (antes == NULL)
            inicio_do_guia = inicio_do_passo;
    }
}

static Rectangle com_folga(Rectangle area, float folga)
{
    return (Rectangle){ area.x - folga, area.y - folga, area.width + 2.0f * folga, area.height + 2.0f * folga };
}

/** O menor retângulo que contém os dois. */
static Rectangle unir_areas(Rectangle a, Rectangle b)
{
    float x = fminf(a.x, b.x);
    float y = fminf(a.y, b.y);

    return (Rectangle){ x, y, fmaxf(a.x + a.width, b.x + b.width) - x, fmaxf(a.y + a.height, b.y + b.height) - y };
}

/** Acha a área de um botão já registrado neste quadro. */
static bool area_do_botao(int id, Rectangle *area)
{
    for (int i = 0; i < total_de_botoes; i++) {
        if (botoes[i].id == id) {
            *area = botoes[i].area;
            return true;
        }
    }

    return false;
}

/** O botão que leva à tarefa do passo, na tela que está aberta; BOTAO_NENHUM nos passos de ler. */
static int botao_da_tarefa(const TutorialPasso *passo)
{
    switch (passo->tarefa) {
        case TUTORIAL_LER:
            break;

        case TUTORIAL_VER_CARTILHA:
            return cartilha_aberta ? BOTAO_FECHAR_CARTILHA : BOTAO_CARTILHA;

        case TUTORIAL_PASSAR_OU_PAGAR:
            return BOTAO_PASSAR_OU_PAGAR;

        case TUTORIAL_APOSTAR:
            return BOTAO_APOSTAR;

        case TUTORIAL_TRAPACEAR:
            if (tela_de_trapacas == TRAPACAS_FECHADAS)
                return BOTAO_TRAPACAS;

            if (tela_de_trapacas == TRAPACAS_RISCO)
                return BOTAO_CONTINUAR_TRAPACA;

            /* Na lista, primeiro a linha da trapaça; com ela escolhida, o USAR. */
            for (int g = 0; g < GRUPOS_DE_TRAPACA; g++) {
                if (PEDIDO_DO_GRUPO[g] == passo->trapaca)
                    return g == grupo_destacado ? BOTAO_USAR : BOTAO_TRAPACA + g;
            }
            break;

        case TUTORIAL_PUXAR_GATILHO:
            return BOTAO_CONTINUAR;
    }

    return BOTAO_NENHUM;
}

static void acender_com_folga(Rectangle area, float folga)
{
    if (total_de_areas_acesas < AREAS_ACESAS_MAXIMAS)
        areas_acesas[total_de_areas_acesas++] = com_folga(area, folga);
}

static void acender(Rectangle area)
{
    acender_com_folga(area, 8.0f);
}

/** Marca as partes da mesa de que o passo fala. Os botões da vez já precisam estar registrados. */
static void acender_o_destaque(const TutorialPasso *passo, const Partida *partida)
{
    int no_board = (int)partida->mao.cartas_no_board;
    Rectangle area;

    total_de_areas_acesas = 0;

    switch (passo->destaque) {
        case DESTAQUE_NENHUM:
        case DESTAQUE_MESA:
            break;

        case DESTAQUE_FICHAS:
            acender(AREA_DAS_FICHAS_DO_JOGADOR);
            acender(AREA_DAS_FICHAS_DO_ADVERSARIO);
            break;

        case DESTAQUE_SUAS_CARTAS:
            acender(unir_areas(AREAS_DO_JOGADOR[0], AREAS_DO_JOGADOR[1]));
            break;

        case DESTAQUE_POTE:
            acender(AREA_DO_POTE);
            acender(AREA_DA_APOSTA_DO_JOGADOR);
            acender(AREA_DA_APOSTA_DO_ADVERSARIO);
            break;

        case DESTAQUE_CARTAS_DA_MESA:
            if (no_board > 0) {
                acender(unir_areas(area_da_carta_do_board(0), area_da_carta_do_board(no_board - 1)));
                acender(unir_areas(AREAS_DO_JOGADOR[0], AREAS_DO_JOGADOR[1]));
                acender(AREA_DA_MELHOR_MAO);
            }
            break;

        case DESTAQUE_SUSPEITA:
            acender(AREA_DA_SUSPEITA);
            break;

        case DESTAQUE_TAREFA:
            if (!area_do_botao(botao_da_tarefa(passo), &area))
                break;

            /* O seletor do valor faz parte de apostar. Ele fica 8 px acima do botão, e com
             * metade da folga de sempre as duas molduras encostam em vez de se cruzar. */
            if (passo->tarefa == TUTORIAL_APOSTAR && seletor_da_aposta_visivel) {
                acender_com_folga(seletor_da_aposta.area, 4.0f);
                acender_com_folga(area, 4.0f);
            } else {
                acender(area);
            }
            break;
    }
}

/** Insertion Sort de poucos valores, do menor para o maior. */
static void ordenar_cortes(float *valores, int quantidade)
{
    for (int i = 1; i < quantidade; i++) {
        float valor = valores[i];
        int j = i;

        for (; j > 0 && valores[j - 1] > valor; j--)
            valores[j] = valores[j - 1];

        valores[j] = valor;
    }
}

/**
 * Pinta a tela inteira, menos as áreas acesas. As bordas delas cortam a tela em
 * linhas e colunas, e cada pedaço fica todo dentro ou todo fora de uma área.
 */
static void pintar_fora_das_areas_acesas(Color cor)
{
    float x[2 * AREAS_ACESAS_MAXIMAS + 2] = { 0.0f, (float)LARGURA_TELA };
    float y[2 * AREAS_ACESAS_MAXIMAS + 2] = { 0.0f, (float)ALTURA_TELA };
    int cortes = 2;

    for (int i = 0; i < total_de_areas_acesas; i++) {
        x[cortes] = areas_acesas[i].x;
        y[cortes++] = areas_acesas[i].y;
        x[cortes] = areas_acesas[i].x + areas_acesas[i].width;
        y[cortes++] = areas_acesas[i].y + areas_acesas[i].height;
    }

    ordenar_cortes(x, cortes);
    ordenar_cortes(y, cortes);

    for (int linha = 0; linha + 1 < cortes; linha++) {
        for (int coluna = 0; coluna + 1 < cortes; coluna++) {
            Rectangle pedaco = { x[coluna], y[linha], x[coluna + 1] - x[coluna], y[linha + 1] - y[linha] };
            Vector2 meio = { pedaco.x + pedaco.width / 2.0f, pedaco.y + pedaco.height / 2.0f };
            bool aceso = pedaco.width <= 0.0f || pedaco.height <= 0.0f;

            for (int i = 0; i < total_de_areas_acesas; i++)
                aceso = aceso || CheckCollisionPointRec(meio, areas_acesas[i]);

            if (!aceso)
                DrawRectangleRec(pedaco, cor);
        }
    }
}

/** Moldura que pulsa em volta do que o guia aponta. */
static void moldura_do_guia(Rectangle area)
{
    float pulso = 0.5f + 0.5f * sinf((float)GetTime() * 4.0f);

    DrawRectangleLinesEx(area, 3.0f, Fade(PAINEL_OURO_VIVO, 0.45f + 0.55f * pulso));
}

/**
 * Escurece a mesa em volta do que o passo mostra. Vem antes de MÃOS e MENU, que
 * valem o tutorial inteiro, e some aos poucos quando outra tela abre por cima.
 */
static void escurecer_em_volta_do_passo(const Partida *partida)
{
    bool na_mesa = guia_a_vista != NULL && tela_de_trapacas == TRAPACAS_FECHADAS &&
                   partida->situacao != PARTIDA_ROLETA;
    float alvo = na_mesa && guia_a_vista->destaque != DESTAQUE_MESA ? 1.0f : 0.0f;

    if (guia == NULL)
        return;

    if (na_mesa)
        acender_o_destaque(guia_a_vista, partida);

    escuro_do_guia += (alvo - escuro_do_guia) * passo_do_quadro(10.0f);

    if (escuro_do_guia > 0.01f)
        pintar_fora_das_areas_acesas(Fade(BLACK, 0.66f * escuro_do_guia));

    if (na_mesa) {
        for (int i = 0; i < total_de_areas_acesas; i++)
            moldura_do_guia(areas_acesas[i]);
    }
}

/** Faixa do guia por cima de outra tela: só o texto, centralizado na altura. */
static void desenhar_faixa_do_guia(Rectangle area, const char *texto, int tamanho)
{
    int linhas = 1 + texto_medir(texto, tamanho) / (int)(area.width - 40.0f);
    float altura = (float)(linhas * (tamanho + tamanho / 3) - tamanho / 3);

    painel_desenhar(area, 1.0f);
    painel_texto_quebrado(texto, (Rectangle){ area.x + 20.0f, area.y + (area.height - altura) / 2.0f,
                                              area.width - 40.0f, altura }, tamanho, PAINEL_TEXTO);
}

/**
 * A caixa do passo. Na mesa e na roleta, ela tem o título, o número do passo, o
 * texto e, nos passos de ler, o botão de seguir. Nas telas das trapaças, que
 * ocupam quase tudo, vira uma faixa com o texto daquela tela.
 */
static void desenhar_caixa_do_guia(const Partida *partida)
{
    const TutorialPasso *passo = guia_a_vista;
    Rectangle area = partida->situacao == PARTIDA_ROLETA ? (Rectangle){ 70.0f, 16.0f, 560.0f, 138.0f }
                                                         : (Rectangle){ 32.0f, 14.0f, 1000.0f, 112.0f };
    float abertura;
    float conteudo;
    float largura;
    char numero[32];

    if (tela_de_trapacas != TRAPACAS_FECHADAS) {
        desenhar_faixa_do_guia((Rectangle){ 32.0f, 8.0f, 1216.0f, 62.0f },
                               tela_de_trapacas == TRAPACAS_RISCO ? passo->texto_no_risco : passo->texto_na_tela, 18);
        return;
    }

    abertura = painel_suave(painel_progresso(inicio_do_guia, 0.25));
    conteudo = painel_suave(painel_progresso(inicio_do_passo, 0.25));
    largura = area.width - 48.0f - (passo->tarefa == TUTORIAL_LER ? 210.0f : 0.0f);

    painel_desenhar(area, abertura);
    texto_desenhar(passo->titulo, (int)(area.x + 24.0f), (int)(area.y + 14.0f), 22, Fade(PAINEL_OURO_VIVO, conteudo));
    snprintf(numero, sizeof numero, "%d de %d", guia_numero, guia_total);
    texto_a_direita(numero, area.x + area.width - 24.0f, area.y + 18.0f, 15, Fade(PAINEL_TEXTO_SUAVE, abertura));
    painel_texto_quebrado(passo->texto, (Rectangle){ area.x + 24.0f, area.y + 46.0f, largura, area.height - 56.0f },
                          18, Fade(PAINEL_TEXTO, conteudo));

    if (passo->tarefa == TUTORIAL_LER)
        botao_de_painel((Rectangle){ area.x + area.width - 204.0f, area.y + area.height - 64.0f, 180.0f, 46.0f },
                        guia_numero == guia_total ? "CONCLUIR" : "CONTINUAR", 19, true, true, BOTAO_CONTINUAR);
}

/** A caixa do passo e a moldura no botão dele, por cima da mesa, das trapaças ou da roleta. */
static void desenhar_guia(const Partida *partida)
{
    Rectangle botao;

    if (guia_a_vista == NULL)
        return;

    desenhar_caixa_do_guia(partida);

    /* Na mesa, o destaque já contornou o botão da vez; falta o MÃOS, que fica fora do escuro. */
    if ((tela_de_trapacas != TRAPACAS_FECHADAS || partida->situacao == PARTIDA_ROLETA ||
         guia_a_vista->tarefa == TUTORIAL_VER_CARTILHA) &&
        area_do_botao(botao_da_tarefa(guia_a_vista), &botao))
        moldura_do_guia(com_folga(botao, 6.0f));
}

/** No passo da cartilha, a faixa com o texto e a moldura no botão que volta à mesa, por cima dela. */
static void desenhar_guia_na_cartilha(void)
{
    Rectangle botao;

    if (!cartilha_aberta || guia_a_vista == NULL || guia_a_vista->tarefa != TUTORIAL_VER_CARTILHA)
        return;

    desenhar_faixa_do_guia((Rectangle){ 32.0f, 2.0f, 1216.0f, 34.0f }, guia_a_vista->texto_na_tela, 17);

    if (area_do_botao(botao_da_tarefa(guia_a_vista), &botao))
        moldura_do_guia(com_folga(botao, 6.0f));
}

void interface_mesa_desenhar(const Partida *partida, PokerChips aposta_escolhida)
{
    const Mao *mao = &partida->mao;
    const PokerTable *mesa = &mao->mesa;
    bool terminou = mao->situacao == MAO_ENCERRADA || mao->situacao == MAO_REGISTRADA;
    bool resultado_cobre_mesa = partida->situacao == PARTIDA_CONFRONTO_VENCIDO ||
                               partida->situacao == PARTIDA_JOGADOR_FALIDO ||
                               partida->situacao == PARTIDA_ROLETA;
    bool showdown_antes_do_resultado = terminou && mao->resultado.showdown && resultado_cobre_mesa;
    /* Num all-in antes do river, a partida fecha a mão na hora, e as cartas que faltam ainda vão
     * abrir na mesa. Até a última virar, nada na tela pode contar quem ganhou. */
    bool cartas_por_abrir = terminou && mao->resultado.showdown && animacoes_ativas();
    /* Com o aviso da roleta aberto, o rodapé da mesa fica como no painel de espera: os botões e a
     * suspeita da situação nova contariam o resultado antes de o tambor parar. */
    PartidaSituacao situacao_mostrada = aviso_aberto == AVISO_ROLETA ? PARTIDA_ROLETA : partida->situacao;
    PokerChips pote;
    PokerChips fichas_jogador;
    PokerChips fichas_adversario;

    if (showdown_antes_do_resultado && !animacoes_ativas() && inicio_da_revelacao < 0.0)
        inicio_da_revelacao = GetTime();
    revelacao_em_andamento = cartas_por_abrir ||
                             (showdown_antes_do_resultado && GetTime() - inicio_da_revelacao < 1.5);

    registrar_disponibilidade(partida);
    atualizar_guia(partida);
    jogador_tem_mao = categoria_da_mao_do_jogador(partida, &categoria_do_jogador_vista);

    if (cartilha_aberta && cartilha_segue_a_mao && jogador_tem_mao) {
        mao_destacada = (int)POKER_STRAIGHT_FLUSH - (int)categoria_do_jogador_vista;
        cartilha_segue_a_mao = false;
    }

    cartilha_disponivel = false;
    comecar_desenho();
    cartas_do_adversario_visiveis = false;

    if (partida->situacao == PARTIDA_CONFRONTO_VENCIDO && !revelacao_em_andamento && textura_vitoria.id != 0) {
        DrawTexturePro(
            textura_vitoria,
            (Rectangle){ 0, 0, (float)textura_vitoria.width, (float)textura_vitoria.height },
            (Rectangle){ 0, 0, (float)LARGURA_TELA, (float)ALTURA_TELA },
            (Vector2){ 0, 0 },
            0.0f,
            WHITE
        );

        botao_de_texto("CONTINUAR", 100, 540, 28, COR_OURO, BOTAO_CONTINUAR);
        botao_de_texto("MENU PRINCIPAL", 100, 590, 24, COR_TEXTO_SUAVE, BOTAO_VOLTAR_DA_MESA);
        desenhar_cartilha();
        terminar_desenho();
        return;
    } else if ((partida->situacao == PARTIDA_JOGADOR_FALIDO ||
                (partida->situacao == PARTIDA_JOGADOR_MORTO && aviso_aberto == AVISO_NENHUM)) &&
               !revelacao_em_andamento && textura_derrota.id != 0) {
        /* A morte na roleta também acaba aqui, depois do aviso do BANG. */
        DrawTexturePro(
            textura_derrota,
            (Rectangle){ 0, 0, (float)textura_derrota.width, (float)textura_derrota.height },
            (Rectangle){ 0, 0, (float)LARGURA_TELA, (float)ALTURA_TELA },
            (Vector2){ 0, 0 },
            0.0f,
            WHITE
        );

        botao_de_texto("TENTAR NOVAMENTE", 100, 540, 28, COR_OURO, BOTAO_CONTINUAR);
        botao_de_texto("MENU PRINCIPAL", 100, 590, 24, COR_TEXTO_SUAVE, BOTAO_VOLTAR_DA_MESA);
        desenhar_cartilha();
        terminar_desenho();
        return;
    }

    if (textura_mesa.id != 0) {
        DrawTexturePro(
            textura_mesa,
            (Rectangle){ 0, 0, (float)textura_mesa.width, (float)textura_mesa.height },
            (Rectangle){ 0, 0, (float)LARGURA_TELA, (float)ALTURA_TELA },
            (Vector2){ 0, 0 },
            0.0f,
            WHITE
        );
    }

    desenhar_personagens_na_mesa(partida);

    if (animacoes_iniciais_ativas()) {
        animacoes_desenhar();
        desenhar_cartilha();
        terminar_desenho();
        return;
    }

    cartas_do_adversario_visiveis = adversario_recebeu_cartas && mao->situacao != MAO_VAZIA &&
                                    !adversario_mostra_as_cartas(mao);

    pote = apostas_mesa_pote_do_centro(partida);
    fichas_jogador = terminou ? partida->torneio.fichas_jogador : mesa->player[TORNEIO_ASSENTO_JOGADOR].chips;
    fichas_adversario = terminou ? partida->torneio.fichas_adversario : mesa->player[TORNEIO_ASSENTO_ADVERSARIO].chips;

    if (cartas_por_abrir) {
        /* O motor já pagou o pote: aqui ele continua no centro, e o prêmio fica fora das fichas. */
        pote = mao->resultado.contested - apostas_mesa_na_frente();
        fichas_jogador = mesa->player[TORNEIO_ASSENTO_JOGADOR].chips - mao->resultado.award[TORNEIO_ASSENTO_JOGADOR];
        fichas_adversario = mesa->player[TORNEIO_ASSENTO_ADVERSARIO].chips -
                            mao->resultado.award[TORNEIO_ASSENTO_ADVERSARIO];
    }

    desenhar_contador(AREA_DO_POTE, "POTE", pote);
    desenhar_contador(AREA_DAS_FICHAS_DO_JOGADOR, "FICHAS", fichas_jogador);
    desenhar_contador(AREA_DAS_FICHAS_DO_ADVERSARIO, "FICHAS", fichas_adversario);
    apostas_mesa_desenhar(partida, AREA_DAS_FICHAS_DO_JOGADOR, AREA_DAS_FICHAS_DO_ADVERSARIO, AREA_DO_POTE);

    desenhar_cartas_da_mesa(partida);
    desenhar_melhor_mao(partida);
    desenhar_resultado_do_showdown(partida);
    animacoes_desenhar();

    switch (situacao_mostrada) {
        case PARTIDA_VEZ_DO_JOGADOR:
            if (tela_de_trapacas == TRAPACAS_FECHADAS)
                desenhar_acoes_do_jogador(partida, aposta_escolhida);
            break;

        case PARTIDA_VEZ_DO_ADVERSARIO:
            texto_desenhar("VEZ DO ADVERSÁRIO...",
                           (int)(BOTOES_DA_MESA_DIREITA - (float)texto_medir("VEZ DO ADVERSÁRIO...", 22)),
                           (int)BOTOES_DA_MESA_Y + 14, 22, PAINEL_OURO);
            break;

        case PARTIDA_MAO_ENCERRADA:
            if (guia == NULL && !revelacao_em_andamento)
                botao_unico_da_mesa("PRÓXIMA MÃO", BOTAO_CONTINUAR);
            break;

        case PARTIDA_CONFRONTO_VENCIDO:
            if (!revelacao_em_andamento)
                botao_unico_da_mesa("PRÓXIMO ADVERSÁRIO", BOTAO_CONTINUAR);
            break;

        case PARTIDA_JOGADOR_MORTO:
        case PARTIDA_JOGADOR_FALIDO:
            if (!revelacao_em_andamento)
                botao_unico_da_mesa("RECOMEÇAR", BOTAO_CONTINUAR);
            break;

        case PARTIDA_CAMPEAO:
            if (!revelacao_em_andamento)
                botao_unico_da_mesa("CAMPEÃO! JOGAR DE NOVO", BOTAO_CONTINUAR);
            break;

        case PARTIDA_ROLETA:
        case PARTIDA_VAZIA:
            break;
    }

    /* No canto de baixo à esquerda: o último acontecimento e a suspeita. Com um aviso aberto
     * ou uma carta ainda por abrir, a linha espera: ela contaria o resultado da roleta antes
     * de o tambor parar, e a carta ou quem ganhou antes de a mesa mostrar. */
    if (eventos_registrados > 0 && aviso_aberto == AVISO_NENHUM && !animacoes_ativas())
        texto_desenhar(registro_de_eventos[eventos_registrados - 1], 32, 608, 16, COR_TEXTO_SUAVE);

    /* Na falência, a suspeita só sai com a mesa: sumir na revelação contaria a derrota. */
    if (situacao_mostrada != PARTIDA_ROLETA || revelacao_em_andamento)
        desenhar_suspeita_na_mesa(partida);

    escurecer_em_volta_do_passo(partida);

    /* A cartilha das mãos e a volta ao menu ficam sozinhas no alto da tela. A cartilha
     * não abre na revelação do showdown que decide o confronto: ela dura 1,5 s no
     * relógio e passaria escondida atrás da cartilha. Enquanto as cartas de um all-in
     * abrem, vale para toda mão: apagar só na que decide contaria quem ganhou. */
    if (tela_de_trapacas == TRAPACAS_FECHADAS) {
        botao_da_mesa((Rectangle){ 1048.0f, 20.0f, 100.0f, 34.0f }, "MÃOS", false, !revelacao_em_andamento,
                      BOTAO_CARTILHA);
        botao_da_mesa((Rectangle){ 1160.0f, 20.0f, 100.0f, 34.0f }, "MENU", false, true, BOTAO_VOLTAR_DA_MESA);
    }

    if (partida->situacao == PARTIDA_ROLETA && aviso_aberto == AVISO_NENHUM && !revelacao_em_andamento)
        desenhar_roleta(partida);

    desenhar_trapacas(partida);

    /* O recado do suborno diz se a carta comprada veio. Num all-in ele não aparece: com as cartas
     * fechadas, contaria antes da hora, e depois da última a linha do canto diz o mesmo. */
    if (cartas_por_abrir)
        inicio_do_recado = -100.0;
    else
        desenhar_recado();

    desenhar_carta_ampliada();
    desenhar_aviso(partida);
    desenhar_guia(partida);

    /* O M vale o mesmo que o botão MÃOS: só abre a cartilha se o botão ficou clicável,
     * sem uma tela das trapaças, um aviso, a carta marcada ampliada ou a roleta por cima. */
    cartilha_disponivel = botao_registrado(BOTAO_CARTILHA);
    desenhar_cartilha();
    desenhar_guia_na_cartilha();
    terminar_desenho();
}
