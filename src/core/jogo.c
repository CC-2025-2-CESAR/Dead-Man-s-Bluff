#include "core/configuracoes.h"
#include "core/jogo.h"
#include "core/partida.h"
#include "core/salvamento.h"
#include "core/tutorial.h"
#include "ui/interface.h"
#include "ui/animacoes.h"
#include "ui/audio.h"

#include <limits.h>
#include <stdbool.h>
#include <time.h>

#define PAUSA_DO_ADVERSARIO 0.8

/** Telas e fases pelas quais o jogo passa. */
typedef enum {
    ESTADO_MENU,
    ESTADO_MESA,
    ESTADO_TUTORIAL,
    ESTADO_CONFIGURACOES,
    ESTADO_CONFIRMAR_NOVO_JOGO,
    ESTADO_SAIR
} EstadoJogo;

/**
 * Tudo o que a tela da mesa guarda entre quadros.
 *
 * partida: a partida em andamento.
 * ativa: se a partida foi iniciada e ainda não foi encerrada.
 * espera_do_adversario: segundos que o adversário já esperou para agir.
 * aposta: total de aposta que o jogador está ajustando, ou 0.
 */
typedef struct {
    Partida partida;
    bool ativa;
    double espera_do_adversario;
    PokerChips aposta;
} Mesa;

static Mesa mesa;

/* O tutorial joga numa mesa só dele, que nunca passa por salvar_progresso: o jogo
 * salvo continua como estava. */
static Mesa mesa_do_tutorial;
static Tutorial tutorial;

static Configuracoes configuracoes;
static int selecao_da_resolucao;
static OpcaoMenu opcao_do_menu;
static bool ha_jogo_salvo;
static const char *aviso_do_menu;
static bool restaurando_eventos;

/**
 * Confere se há um jogo salvo e põe a seleção do menu em Continuar, se houver,
 * ou em Novo jogo.
 */
static void atualizar_menu(void)
{
    ha_jogo_salvo = salvamento_existe(SALVAMENTO_ARQUIVO);
    opcao_do_menu = ha_jogo_salvo ? MENU_CONTINUAR : MENU_NOVO_JOGO;
}

/**
 * Guarda a partida em andamento no arquivo de salvamento. Quando a partida
 * acabou, por falência ou título, apaga o salvamento, porque não há mais o
 * que continuar. Uma falha ao gravar não interrompe o jogo.
 */
static void salvar_progresso(const Mesa *mesa)
{
    PartidaSalva salva;

    if (!mesa->ativa)
        return;

    if (mesa->partida.situacao == PARTIDA_JOGADOR_FALIDO ||
        mesa->partida.situacao == PARTIDA_JOGADOR_MORTO ||
        mesa->partida.situacao == PARTIDA_CAMPEAO)
        salvamento_apagar(SALVAMENTO_ARQUIVO);
    else if (partida_exportar(&mesa->partida, &salva))
        salvamento_gravar(&salva, SALVAMENTO_ARQUIVO);
}

/**
 * Retoma a partida do arquivo de salvamento.
 *
 * @return true se a partida voltou ao ponto em que foi guardada.
 */
static bool continuar_partida(Mesa *mesa)
{
    PartidaSalva salva;

    interface_mesa_limpar_eventos();
    mesa->espera_do_adversario = 0.0;
    mesa->aposta = 0;
    mesa->ativa = salvamento_ler(SALVAMENTO_ARQUIVO, &salva) &&
                  partida_restaurar(&mesa->partida, &salva);
    if (mesa->ativa) {
        animacoes_ignorar_proximo_inicio();
        restaurando_eventos = true;
    }
    return mesa->ativa;
}

/**
 * Executa um quadro da tela inicial: lê a entrada, desenha o menu e
 * devolve o estado seguinte (continua no menu, retoma o jogo salvo, começa
 * um jogo novo, abre o tutorial, vai para as configurações ou sai).
 */
static EstadoJogo executar_quadro_menu(void)
{
    bool confirmou = interface_menu_atualizar(&opcao_do_menu, ha_jogo_salvo);

    interface_menu_desenhar(opcao_do_menu, ha_jogo_salvo, aviso_do_menu);

    if (!confirmou)
        return ESTADO_MENU;

    aviso_do_menu = NULL;

    switch (opcao_do_menu) {
        case MENU_CONTINUAR:
            if (continuar_partida(&mesa))
                return ESTADO_MESA;

            salvamento_apagar(SALVAMENTO_ARQUIVO);
            atualizar_menu();
            aviso_do_menu = "Não foi possível carregar o jogo salvo.";
            return ESTADO_MENU;

        case MENU_NOVO_JOGO:
            return ha_jogo_salvo ? ESTADO_CONFIRMAR_NOVO_JOGO : ESTADO_MESA;

        case MENU_TUTORIAL:
            return ESTADO_TUTORIAL;

        case MENU_CONFIGURACOES:
            selecao_da_resolucao = configuracoes.resolucao;
            return ESTADO_CONFIGURACOES;

        case MENU_SAIR:
        case MENU_TOTAL:
            break;
    }

    return ESTADO_SAIR;
}

/**
 * Executa um quadro da pergunta que aparece ao começar um jogo novo quando
 * já existe um salvo, porque o jogo novo o substitui.
 */
static EstadoJogo executar_quadro_confirmar_novo_jogo(void)
{
    RespostaConfirmacao resposta = interface_confirmacao_ler_resposta();

    interface_confirmacao_desenhar("COMEÇAR UM JOGO NOVO?",
                                   "O jogo salvo será apagado e não poderá ser retomado.");

    if (resposta == RESPOSTA_SIM)
        return ESTADO_MESA;

    return resposta == RESPOSTA_NAO ? ESTADO_MENU : ESTADO_CONFIRMAR_NOVO_JOGO;
}

/**
 * Executa um quadro da tela de configurações: move a seleção, aplica a
 * resolução escolhida se ela cabe no monitor e volta ao menu quando o
 * jogador pede.
 */
static EstadoJogo executar_quadro_configuracoes(void)
{
    EntradaConfiguracoes entrada = interface_configuracoes_ler_entrada(selecao_da_resolucao);

    if (entrada.voltar) {
        configuracoes_salvar_volumes(&configuracoes, "audio.cfg");
        return ESTADO_MENU;
    }

    if (entrada.apontada >= 0)
        selecao_da_resolucao = entrada.apontada;

    selecao_da_resolucao = (selecao_da_resolucao + entrada.movimento +
                           RESOLUCOES_TOTAL + VOLUMES_TOTAL) % (RESOLUCOES_TOTAL + VOLUMES_TOTAL);

    if (entrada.canal_volume >= 0 && entrada.canal_volume < VOLUMES_TOTAL) {
        CanalVolume canal = (CanalVolume)entrada.canal_volume;
        int volume = entrada.volume >= 0 ? entrada.volume
                   : configuracoes_volume(&configuracoes, canal) + entrada.ajuste_volume;
        int anterior = configuracoes_volume(&configuracoes, canal);

        configuracoes_definir_volume(&configuracoes, canal, volume);
        if (configuracoes_volume(&configuracoes, canal) != anterior) {
            audio_atualizar(0.0, &configuracoes);
            if (canal == VOLUME_SFX)
                audio_tocar(SOM_COLOCAR_CARTA);
        }
    }

    if (entrada.confirmar && selecao_da_resolucao < RESOLUCOES_TOTAL &&
        interface_aplicar_resolucao(configuracoes_resolucao(selecao_da_resolucao)))
        configuracoes_escolher_resolucao(&configuracoes, selecao_da_resolucao);

    interface_configuracoes_desenhar(&configuracoes, selecao_da_resolucao);

    return ESTADO_CONFIGURACOES;
}

/**
 * Começa uma partida nova, com a semente tirada do relógio, e já a guarda,
 * no lugar de qualquer jogo salvo antes.
 *
 * @return true se a partida começou.
 */
static bool iniciar_partida(Mesa *mesa)
{
    interface_mesa_limpar_eventos();
    mesa->espera_do_adversario = 0.0;
    mesa->aposta = 0;
    mesa->ativa = partida_iniciar(&mesa->partida, (unsigned)time(NULL));

    if (mesa->ativa)
        salvar_progresso(mesa);

    return mesa->ativa;
}

/** Encerra a partida em andamento, se houver, e libera o que ela guarda. */
static void encerrar_partida(Mesa *mesa)
{
    audio_parar_efeitos();
    partida_encerrar(&mesa->partida);
    mesa->ativa = false;
}

/** Entrega à interface os eventos que a partida registrou desde o último quadro. */
static void repassar_eventos(Partida *partida)
{
    EventoJogo evento;

    audio_suspender_efeitos(restaurando_eventos);
    while (fila_eventos_retirar(&partida->eventos, &evento)) {
        interface_mesa_registrar_evento(&evento);

        if (restaurando_eventos)
            continue;

        if (evento.tipo == EVENTO_TRAPACA) {
            if (evento.trapaca.resultado == TRAPACA_DESCOBERTA)
                audio_tocar(SOM_TENSAO);
            else if (evento.trapaca.resultado == TRAPACA_SUCESSO &&
                     (evento.trapaca.pedido == PEDIDO_SUBORNO_VER ||
                      evento.trapaca.pedido == PEDIDO_MANGA))
                audio_tocar(SOM_VIRAR_CARTA);
        } else if (evento.tipo == EVENTO_ROLETA) {
            audio_parar_efeitos();
            audio_tocar(SOM_GIRAR_TAMBOR);
            audio_agendar(evento.roleta.morreu ? SOM_DISPARO : SOM_ENGATILHAR, 1.05);
        }
    }
    audio_suspender_efeitos(false);
    restaurando_eventos = false;
}

/** Quantas fichas o jogador somou à aposta neste quadro: uma por vez, ou um big blind com Shift. */
static int fichas_do_ajuste(const Partida *partida, const EntradaMesa *entrada)
{
    PokerChips blind = partida->mao.mesa.big_blind;

    if (!entrada->ajuste_rapido)
        return entrada->ajuste_aposta;

    return entrada->ajuste_aposta * (blind > INT_MAX ? INT_MAX : (int)blind);
}

/**
 * Faz a partida andar um quadro: aplica o que o jogador pediu na vez dele,
 * deixa o adversário agir depois de uma pausa e segue para a mão ou a partida
 * seguinte quando o jogador pede.
 *
 * @param entrada o que o jogador fez neste quadro.
 * @param tempo segundos que o quadro durou.
 * @return true se a partida avançou neste quadro, e então vale guardá-la.
 */
static bool atualizar_partida(Mesa *mesa, const EntradaMesa *entrada, double tempo)
{
    Partida *partida = &mesa->partida;
    bool avancou = false;

    switch (partida->situacao) {
        case PARTIDA_VEZ_DO_JOGADOR:
            /* A trapaça não gasta a vez; se for descoberta, a partida passa para a roleta. */
            if (entrada->pedido.tipo != PEDIDO_NENHUM &&
                partida_trapacear(partida, entrada->pedido, NULL) == POKER_OK)
                avancou = true;

            if (partida->situacao != PARTIDA_VEZ_DO_JOGADOR)
                break;

            if (entrada->definir_aposta)
                mesa->aposta = entrada->aposta_definida;

            mesa->aposta = partida_ajustar_aposta(partida, mesa->aposta, fichas_do_ajuste(partida, entrada));

            if (entrada->comando != COMANDO_NENHUM &&
                partida_comando_jogador(partida, entrada->comando, mesa->aposta) == POKER_OK) {
                mesa->aposta = 0;
                mesa->espera_do_adversario = 0.0;
                avancou = true;
            }
            break;

        case PARTIDA_VEZ_DO_ADVERSARIO:
            mesa->espera_do_adversario += tempo;

            if (mesa->espera_do_adversario >= PAUSA_DO_ADVERSARIO) {
                avancou = partida_agir_adversario(partida, NULL) == POKER_OK;
                mesa->espera_do_adversario = 0.0;
            }
            break;

        case PARTIDA_MAO_ENCERRADA:
        case PARTIDA_CONFRONTO_VENCIDO:
            if (entrada->continuar) {
                avancou = partida_continuar(partida);
                mesa->espera_do_adversario = 0.0;
            }
            break;

        case PARTIDA_ROLETA:
            if (entrada->continuar) {
                avancou = partida_puxar_gatilho(partida);
                mesa->espera_do_adversario = 0.0;
            }
            break;

        case PARTIDA_JOGADOR_FALIDO:
        case PARTIDA_JOGADOR_MORTO:
        case PARTIDA_CAMPEAO:
            if (entrada->continuar)
                iniciar_partida(mesa);
            break;

        case PARTIDA_VAZIA:
            break;
    }

    return avancou;
}

/**
 * Executa um quadro da mesa: lê a entrada, faz a partida andar, guarda o
 * progresso quando ela avança, entrega os eventos à interface e desenha.
 * Devolve o estado seguinte (continua na mesa ou volta ao menu quando o
 * jogador pede para voltar, já com o jogo guardado para continuar depois).
 */
static EstadoJogo executar_quadro_mesa(void)
{
    EntradaMesa entrada;
    bool modal_estava_aberto;

    if (!mesa.ativa && !iniciar_partida(&mesa))
        return ESTADO_MENU;

    repassar_eventos(&mesa.partida);
    modal_estava_aberto = interface_mesa_modal_aberto();
    entrada = interface_mesa_ler_entrada();

    if (entrada.voltar) {
        salvar_progresso(&mesa);
        encerrar_partida(&mesa);
        atualizar_menu();
        return ESTADO_MENU;
    }

    if (animacoes_ativas()) {
        animacoes_atualizar(interface_tempo_do_quadro());
        interface_mesa_desenhar(&mesa.partida, mesa.aposta);
        return ESTADO_MESA;
    }

    if (modal_estava_aberto || interface_mesa_modal_aberto()) {
        interface_mesa_desenhar(&mesa.partida, mesa.aposta);
        return ESTADO_MESA;
    }

    if (atualizar_partida(&mesa, &entrada, interface_tempo_do_quadro()))
        salvar_progresso(&mesa);

    repassar_eventos(&mesa.partida);
    interface_mesa_desenhar(&mesa.partida, mesa.aposta);

    return ESTADO_MESA;
}

/** Começa a mão guiada do tutorial, sempre do primeiro passo. */
static bool iniciar_tutorial(void)
{
    interface_mesa_limpar_eventos();
    mesa_do_tutorial.espera_do_adversario = 0.0;
    mesa_do_tutorial.aposta = 0;
    mesa_do_tutorial.ativa = tutorial_iniciar(&tutorial, &mesa_do_tutorial.partida);
    return mesa_do_tutorial.ativa;
}

/**
 * Faz o tutorial andar um quadro: o adversário segue o roteiro depois da pausa
 * de sempre, e o que o jogador fez vale se cumpre a tarefa do passo.
 *
 * @return true se o tutorial continua; false se ele acabou, ou se o adversário
 * não pôde seguir o roteiro.
 */
static bool atualizar_tutorial(const EntradaMesa *entrada, double tempo)
{
    Partida *partida = &mesa_do_tutorial.partida;
    TutorialEntrada feito;

    if (partida->situacao == PARTIDA_VEZ_DO_ADVERSARIO) {
        mesa_do_tutorial.espera_do_adversario += tempo;

        if (mesa_do_tutorial.espera_do_adversario < PAUSA_DO_ADVERSARIO)
            return true;

        mesa_do_tutorial.espera_do_adversario = 0.0;
        return tutorial_agir_adversario(&tutorial, partida) == POKER_OK;
    }

    if (entrada->definir_aposta)
        mesa_do_tutorial.aposta = entrada->aposta_definida;

    mesa_do_tutorial.aposta = tutorial_ajustar_aposta(&tutorial, partida, mesa_do_tutorial.aposta,
                                                      fichas_do_ajuste(partida, entrada));
    feito.continuar = entrada->continuar;
    feito.fechou_cartilha = entrada->fechou_cartilha;
    feito.comando = entrada->comando;
    feito.aposta = mesa_do_tutorial.aposta;
    feito.pedido = entrada->pedido;

    if (tutorial_fazer(&tutorial, partida, &feito))
        mesa_do_tutorial.aposta = tutorial_ajustar_aposta(&tutorial, partida, 0, 0);

    return tutorial_passo(&tutorial) != NULL;
}

/**
 * Executa um quadro do tutorial, como executar_quadro_mesa, com o guia por cima
 * da mesa e sem guardar nada. Volta ao menu quando o jogador pede ou quando o
 * último passo acaba.
 */
static EstadoJogo executar_quadro_tutorial(void)
{
    Partida *partida = &mesa_do_tutorial.partida;
    EntradaMesa entrada;
    bool modal_estava_aberto;
    bool continua;

    if (!mesa_do_tutorial.ativa && !iniciar_tutorial())
        return ESTADO_MENU;

    repassar_eventos(partida);
    modal_estava_aberto = interface_mesa_modal_aberto();
    entrada = interface_mesa_ler_entrada();
    continua = !entrada.voltar;

    if (animacoes_ativas()) {
        animacoes_atualizar(interface_tempo_do_quadro());
    } else if (entrada.fechou_cartilha || !(modal_estava_aberto || interface_mesa_modal_aberto())) {
        continua = continua && atualizar_tutorial(&entrada, interface_tempo_do_quadro());
        repassar_eventos(partida);
    }

    if (!continua) {
        encerrar_partida(&mesa_do_tutorial);
        atualizar_menu();

        /* O desenho termina este quadro. Sem ele, o menu leria de novo o ENTER que
         * concluiu o tutorial e já entraria na opção escolhida. */
        interface_menu_desenhar(opcao_do_menu, ha_jogo_salvo, aviso_do_menu);
        return ESTADO_MENU;
    }

    interface_mesa_guiar(tutorial_passo(&tutorial), tutorial.passo + 1, tutorial_total_de_passos());
    interface_mesa_desenhar(partida, mesa_do_tutorial.aposta);
    return ESTADO_TUTORIAL;
}

void jogo_executar(void)
{
    EstadoJogo estado = ESTADO_MENU;

    configuracoes_iniciar(&configuracoes);
    configuracoes_carregar_volumes(&configuracoes, "audio.cfg");
    atualizar_menu();
    interface_iniciar();
    audio_iniciar(&configuracoes);

    while (estado != ESTADO_SAIR && !interface_fechar_solicitado()) {
        switch (estado) {
            case ESTADO_MENU:
                estado = executar_quadro_menu();
                break;

            case ESTADO_MESA:
                estado = executar_quadro_mesa();
                break;

            case ESTADO_TUTORIAL:
                estado = executar_quadro_tutorial();
                break;

            case ESTADO_CONFIGURACOES:
                estado = executar_quadro_configuracoes();
                break;

            case ESTADO_CONFIRMAR_NOVO_JOGO:
                estado = executar_quadro_confirmar_novo_jogo();
                break;

            case ESTADO_SAIR:
                break;
        }
        audio_atualizar(interface_tempo_do_quadro(), &configuracoes);
    }

    if (mesa.ativa) {
        salvar_progresso(&mesa);
        encerrar_partida(&mesa);
    }

    if (mesa_do_tutorial.ativa)
        encerrar_partida(&mesa_do_tutorial);

    configuracoes_salvar_volumes(&configuracoes, "audio.cfg");
    audio_encerrar();
    interface_encerrar();
}
