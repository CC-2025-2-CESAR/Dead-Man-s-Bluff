#ifndef TUTORIAL_H
#define TUTORIAL_H

#include <stdbool.h>

#include "core/partida.h"

/**
 * O que o jogador precisa fazer para um passo do tutorial acabar.
 *
 * TUTORIAL_LER: ler a caixa e pedir para continuar.
 * TUTORIAL_VER_CARTILHA: abrir a cartilha das mãos e fechá-la.
 * TUTORIAL_PASSAR_OU_PAGAR: igualar a aposta do adversário, ou passar se não
 * há aposta.
 * TUTORIAL_APOSTAR: apostar ou aumentar, até o limite do passo.
 * TUTORIAL_TRAPACEAR: usar a trapaça do passo.
 * TUTORIAL_PUXAR_GATILHO: encarar a roleta russa.
 */
typedef enum {
    TUTORIAL_LER = 0,
    TUTORIAL_VER_CARTILHA,
    TUTORIAL_PASSAR_OU_PAGAR,
    TUTORIAL_APOSTAR,
    TUTORIAL_TRAPACEAR,
    TUTORIAL_PUXAR_GATILHO
} TutorialTarefa;

/**
 * A parte da mesa que fica acesa enquanto o passo está na tela. O resto
 * escurece.
 *
 * DESTAQUE_NENHUM: tudo escurece; o passo é só a caixa.
 * DESTAQUE_MESA: nada escurece.
 * DESTAQUE_POTE: o pote e o que cada um já apostou.
 * DESTAQUE_TAREFA: o botão que cumpre a tarefa do passo.
 */
typedef enum {
    DESTAQUE_NENHUM = 0,
    DESTAQUE_MESA,
    DESTAQUE_FICHAS,
    DESTAQUE_SUAS_CARTAS,
    DESTAQUE_POTE,
    DESTAQUE_CARTAS_DA_MESA,
    DESTAQUE_SUSPEITA,
    DESTAQUE_TAREFA
} TutorialDestaque;

/**
 * Um passo do tutorial. Os textos já vêm prontos para a tela; a interface só
 * decide onde a caixa fica.
 *
 * tarefa: o que encerra o passo.
 * destaque: a parte da mesa que fica acesa.
 * titulo e texto: o que a caixa diz com a mesa à vista.
 * texto_na_tela: o que ela diz com a tela da tarefa aberta, que é a cartilha
 * (TUTORIAL_VER_CARTILHA) ou a lista das trapaças (TUTORIAL_TRAPACEAR); NULL
 * nos demais.
 * texto_no_risco: o que ela diz na tela de risco, em TUTORIAL_TRAPACEAR.
 * trapaca e descoberta: em TUTORIAL_TRAPACEAR, a trapaça a usar e se o dealer
 * a descobre.
 * aposta_maxima: em TUTORIAL_APOSTAR, o maior total permitido. Sem ele, um
 * all-in acabaria com a mão antes do fim do roteiro.
 */
typedef struct {
    TutorialTarefa tarefa;
    TutorialDestaque destaque;
    const char *titulo;
    const char *texto;
    const char *texto_na_tela;
    const char *texto_no_risco;
    TipoDePedido trapaca;
    bool descoberta;
    PokerChips aposta_maxima;
} TutorialPasso;

/**
 * Tutorial em andamento: uma mão de verdade, jogada numa Partida comum, com as
 * cartas, as ações do adversário e o resultado das trapaças combinados.
 *
 * passo: índice do passo atual; igual a tutorial_total_de_passos no fim.
 * acoes_do_adversario: quantas ações do roteiro o adversário já fez.
 */
typedef struct {
    int passo;
    int acoes_do_adversario;
} Tutorial;

/**
 * O que o jogador fez num quadro. Quem decide se isso cumpre a tarefa do passo
 * é tutorial_fazer.
 *
 * continuar: pediu para seguir, na caixa ou na roleta.
 * fechou_cartilha: acabou de fechar a cartilha das mãos.
 * comando e aposta: a ação pedida na vez dele e o total de COMANDO_APOSTAR.
 * pedido: a trapaça pedida, ou PEDIDO_NENHUM.
 */
typedef struct {
    bool continuar;
    bool fechou_cartilha;
    ComandoJogador comando;
    PokerChips aposta;
    PedidoTrapaca pedido;
} TutorialEntrada;

/**
 * Começa o tutorial: inicia a partida com as cartas combinadas e vai para o
 * primeiro passo. A partida não pode ser guardada por partida_exportar.
 *
 * @param tutorial recebe o começo do roteiro.
 * @param partida partida zerada ou já usada; quem chama a encerra depois com
 * partida_encerrar.
 * @return true se começou.
 */
bool tutorial_iniciar(Tutorial *tutorial, Partida *partida);

/** Quantos passos o tutorial tem. */
int tutorial_total_de_passos(void);

/**
 * Devolve o passo atual. Ele só vale quando a vez não é do adversário: até lá,
 * a mesa ainda está chegando ao ponto de que o passo fala.
 *
 * @param tutorial tutorial em andamento.
 * @return o passo, ou NULL se o tutorial acabou.
 */
const TutorialPasso *tutorial_passo(const Tutorial *tutorial);

/**
 * Move o valor da aposta como partida_ajustar_aposta, mas só no passo que pede
 * uma aposta, e até o limite dele. Nos outros passos, o valor fica no mínimo.
 *
 * @param tutorial tutorial em andamento.
 * @param partida partida do tutorial.
 * @param atual total escolhido até agora.
 * @param passos quantas fichas somar; negativo para diminuir.
 * @return o novo total; 0 se o jogador não pode apostar agora.
 */
PokerChips tutorial_ajustar_aposta(
    const Tutorial *tutorial,
    const Partida *partida,
    PokerChips atual,
    int passos
);

/**
 * Faz o adversário agir conforme o roteiro.
 *
 * @param tutorial tutorial em andamento.
 * @param partida partida do tutorial, em PARTIDA_VEZ_DO_ADVERSARIO.
 * @return os códigos de partida_agir_adversario_com; POKER_ERR_STATE se o
 * roteiro dele já acabou.
 */
PokerStatus tutorial_agir_adversario(Tutorial *tutorial, Partida *partida);

/**
 * Confere o que o jogador fez com a tarefa do passo. Se cumpre, aplica na
 * partida e vai para o passo seguinte; o que não tem a ver com a tarefa é
 * ignorado.
 *
 * @param tutorial tutorial em andamento.
 * @param partida partida do tutorial.
 * @param entrada o que o jogador fez.
 * @return true se o passo acabou.
 */
bool tutorial_fazer(Tutorial *tutorial, Partida *partida, const TutorialEntrada *entrada);

#endif
