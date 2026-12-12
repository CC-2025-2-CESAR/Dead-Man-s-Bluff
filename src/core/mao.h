#ifndef MAO_H
#define MAO_H

#include <stdbool.h>
#include <stddef.h>

#include "cards/deck.h"
#include "core/eventos.h"
#include "core/torneio.h"
#include "poker.h"

#define MAO_CARTAS_NO_BOARD 5
#define MAO_CARTAS_ORDENADAS (2 + MAO_CARTAS_NO_BOARD)
#define MAO_ACOES_MAXIMAS 512

/**
 * Situação de uma mão.
 *
 * MAO_VAZIA: nenhuma mão em andamento (estado de uma Mao recém-zerada).
 * MAO_EM_ANDAMENTO: há uma rodada de apostas; age o assento mesa.actor.
 * MAO_ENCERRADA: o pote foi pago e o resultado está em Mao.resultado, mas as
 * fichas ainda não foram passadas ao torneio.
 * MAO_REGISTRADA: o resultado já entrou no torneio.
 */
typedef enum {
    MAO_VAZIA = 0,
    MAO_EM_ANDAMENTO,
    MAO_ENCERRADA,
    MAO_REGISTRADA
} MaoSituacao;

/**
 * O que uma trapaça ou o tutorial pode ter pedido para a mão que vai começar.
 *
 * reservar_carta e carta_reservada: tira a carta do baralho antes de
 * embaralhar, para ela ficar com o jogador (a carta da manga) e o baralho
 * continuar sem cartas repetidas.
 * dar_carta_ao_jogador e carta_para_o_jogador: a carta sai do baralho e
 * ocupa o lugar da primeira carta do jogador, que volta ao baralho.
 * cartas_no_topo e quantidade_no_topo: cartas que vão para o topo do baralho
 * já embaralhado, na ordem em que saem. É como o tutorial prepara a mão dele;
 * NULL e 0 deixam o baralho como saiu. O vetor só é lido durante a chamada.
 */
typedef struct {
    bool reservar_carta;
    PokerCard carta_reservada;
    bool dar_carta_ao_jogador;
    PokerCard carta_para_o_jogador;
    const PokerCard *cartas_no_topo;
    size_t quantidade_no_topo;
} MaoAjustes;

/**
 * Resultado de um ajuste que depende do baralho.
 *
 * MAO_AJUSTE_NENHUM: nenhum ajuste foi pedido, ou ainda não houve ocasião.
 * MAO_AJUSTE_APLICADO: a carta foi trocada.
 * MAO_AJUSTE_FALHOU: a carta pedida não estava mais no baralho.
 */
typedef enum {
    MAO_AJUSTE_NENHUM = 0,
    MAO_AJUSTE_APLICADO,
    MAO_AJUSTE_FALHOU
} MaoAjusteResultado;

/**
 * Estado de uma mão de pôquer, do embaralhamento até o pagamento do pote.
 *
 * baralho: cartas que ainda não saíram. É liberado quando a mão termina.
 * mesa: estado do motor de pôquer (fichas, apostas, fase e assento da vez).
 * cartas: cartas de cada assento, indexadas pelo assento.
 * board: cartas comunitárias já distribuídas.
 * cartas_no_board: quantas posições de board estão preenchidas.
 * resultado: resultado do pagamento; só vale depois de MAO_ENCERRADA.
 * situacao: situação atual da mão.
 * eventos: fila que recebe os eventos da mão, ou NULL se ninguém os
 * consome. A fila pertence a quem a criou, não à Mao.
 * acoes: as ações aplicadas com sucesso, na ordem, dos dois assentos. Com o
 * mesmo baralho e as mesmas ações, a mão se refaz igual.
 * quantidade_de_acoes: quantas posições de acoes estão preenchidas.
 * acoes_perdidas: true se passaram de MAO_ACOES_MAXIMAS e o registro ficou
 * incompleto; nesse caso a mão não pode mais ser refeita pelas ações.
 * carta_do_jogador: resultado de MaoAjustes.dar_carta_ao_jogador.
 * carta_forcada_pendente e carta_forcada: uma carta que entra no board como
 * a primeira da próxima rua (ver mao_forcar_proxima_carta_do_board).
 * carta_forcada_resultado: o que aconteceu quando a rua foi distribuída; quem
 * lê pode voltar o campo a MAO_AJUSTE_NENHUM.
 *
 * Inicialize com Mao mao = {0}; antes da primeira chamada a mao_iniciar.
 */
typedef struct {
    Deck baralho;
    PokerTable mesa;
    PokerCard cartas[2][2];
    PokerCard board[MAO_CARTAS_NO_BOARD];
    size_t cartas_no_board;
    PokerResult resultado;
    MaoSituacao situacao;
    FilaEventos *eventos;
    PokerAction acoes[MAO_ACOES_MAXIMAS];
    size_t quantidade_de_acoes;
    bool acoes_perdidas;
    MaoAjusteResultado carta_do_jogador;
    bool carta_forcada_pendente;
    PokerCard carta_forcada;
    MaoAjusteResultado carta_forcada_resultado;
} Mao;

/**
 * Começa uma mão: embaralha, distribui as cartas e inicia o motor com o
 * dealer, os stacks e os blinds do torneio. O embaralhamento usa rand(), e
 * quem chama srand é o jogo.
 *
 * Se algum stack for menor ou igual ao blind, não há ninguém para agir: a
 * mão completa o board e paga o pote ainda dentro desta chamada. Por isso,
 * depois dela, confira Mao.situacao.
 *
 * Libera o baralho de uma mão anterior que tenha ficado aberta. Em caso de
 * falha devolve false e deixa a Mao vazia.
 *
 * Não registra eventos. Para animar a mão, use mao_iniciar_com_eventos.
 *
 * @param mao mão a iniciar, zerada ou já usada.
 * @param torneio torneio em andamento; a mão não o altera.
 * @return true se a mão começou; false se o torneio não está em andamento
 * ou se o baralho ou o motor recusaram a mão.
 */
bool mao_iniciar(Mao *mao, const Torneio *torneio);

/**
 * Faz o mesmo que mao_iniciar e registra na fila os eventos da mão inteira,
 * a começar pelos que acontecem dentro desta chamada: EVENTO_MAO_INICIADA,
 * as cartas de cada assento e, se a mão já se resolver sozinha, o board, o
 * showdown e o pagamento do pote. Os eventos seguintes vêm de mao_agir.
 *
 * @param mao mão a iniciar, zerada ou já usada.
 * @param torneio torneio em andamento; a mão não o altera.
 * @param eventos fila que recebe os eventos, ou NULL para não registrar.
 * @return true se a mão começou.
 */
bool mao_iniciar_com_eventos(
    Mao *mao,
    const Torneio *torneio,
    FilaEventos *eventos
);

/**
 * Faz o mesmo que mao_iniciar_com_eventos, depois de aplicar os ajustes
 * pedidos: tirar uma carta do baralho antes de embaralhar, pôr cartas no topo
 * e dar uma carta específica ao jogador. As cartas e os eventos já saem com
 * os ajustes aplicados. Se a carta para o jogador não estiver no baralho,
 * Mao.carta_do_jogador fica MAO_AJUSTE_FALHOU e a mão segue sem a troca.
 *
 * @param mao mão a iniciar, zerada ou já usada.
 * @param torneio torneio em andamento; a mão não o altera.
 * @param eventos fila que recebe os eventos, ou NULL para não registrar.
 * @param ajustes ajustes pedidos, ou NULL para nenhum.
 * @return true se a mão começou; false também se a carta reservada for
 * inválida, ou se alguma carta do topo for inválida, repetida ou não estiver
 * no baralho.
 */
bool mao_iniciar_com_ajustes(
    Mao *mao,
    const Torneio *torneio,
    FilaEventos *eventos,
    const MaoAjustes *ajustes
);

/**
 * Pede que a primeira carta da próxima rua do board seja a carta dada, no
 * lugar da que sairia do baralho (que volta ao baralho, na mesma posição).
 * Só vale numa mão em andamento que ainda tem uma rua por distribuir, e uma
 * vez por vez. Se a carta já tiver saído do baralho quando a rua for
 * distribuída (foi dada a alguém ou queimada), o pedido falha e o board sai
 * como seria: Mao.carta_forcada_resultado diz o que houve.
 *
 * @param mao mão em andamento.
 * @param carta carta desejada, válida.
 * @return true se o pedido ficou registrado.
 */
bool mao_forcar_proxima_carta_do_board(Mao *mao, PokerCard carta);

/**
 * Aplica a ação do assento da vez (Mao.mesa.actor) e avança a mão até a
 * próxima decisão. Distribui o board a cada rodada, completa o board quando
 * há all-in antes do river e paga o pote com poker_settle ao fim.
 *
 * Uma ação recusada pelo motor não altera a mão e pode ser substituída por
 * outra. Se a mão tem fila de eventos, registra EVENTO_ACAO e os eventos que
 * a ação provocar (board, showdown e pagamento do pote).
 *
 * @param mao mão em andamento.
 * @param acao ação do assento da vez.
 * @return POKER_OK se a ação foi aplicada; POKER_ERR_STATE se não há mão em
 * andamento; os demais códigos vêm do motor.
 */
PokerStatus mao_agir(Mao *mao, PokerAction acao);

/**
 * Passa ao torneio as fichas finais dos dois assentos. Só vale uma vez por
 * mão e só depois que ela foi encerrada.
 *
 * @param mao mão encerrada; vira MAO_REGISTRADA quando o torneio aceita.
 * @param torneio torneio que recebe o resultado.
 * @return true se o torneio aceitou o resultado.
 */
bool mao_registrar_no_torneio(Mao *mao, Torneio *torneio);

/**
 * Libera o baralho de uma mão abandonada no meio, que volta a ser
 * MAO_VAZIA. Pode ser chamada em qualquer situação e mais de uma vez.
 *
 * @param mao mão a liberar.
 */
void mao_liberar(Mao *mao);

/**
 * Ordena as cartas de um assento, as duas da mão mais as do board já
 * reveladas, da maior para a menor, com o Insertion Sort da lista encadeada
 * de cartas (ver cards/lista_cartas.h). Não altera a mão.
 *
 * Quem chama decide o que mostrar: as cartas do adversário só podem aparecer
 * no showdown.
 *
 * @param mao mão já iniciada; uma Mao vazia não tem cartas.
 * @param assento TORNEIO_ASSENTO_JOGADOR ou TORNEIO_ASSENTO_ADVERSARIO.
 * @param saida recebe as cartas ordenadas.
 * @return quantas cartas foram escritas, que são as duas da mão mais as do
 * board; 0 se a mão está vazia, o assento é inválido ou faltou memória.
 */
size_t mao_cartas_ordenadas(
    const Mao *mao,
    int assento,
    PokerCard saida[MAO_CARTAS_ORDENADAS]
);

/**
 * Escolhe a melhor combinação de cinco cartas de um assento com as cartas
 * que já estão à vista (as duas da mão mais o flop, o turn ou o river),
 * usando o avaliador de mãos (poker_evaluate_holdem), e organiza essas cinco
 * da maior para a menor com o Insertion Sort da lista encadeada de cartas.
 * Numa sequência A-2-3-4-5 o ás fica por último, que é onde ela o usa. Não
 * altera a mão.
 *
 * Quem chama decide o que mostrar: as cartas do adversário só podem aparecer
 * no showdown.
 *
 * @param mao mão já iniciada, com pelo menos o flop no board.
 * @param assento TORNEIO_ASSENTO_JOGADOR ou TORNEIO_ASSENTO_ADVERSARIO.
 * @param saida recebe as cinco cartas da combinação, ordenadas.
 * @param valor recebe a avaliação (categoria e desempates), ou NULL.
 * @return true se a combinação foi escolhida; false se a mão está vazia, o
 * assento é inválido, o board ainda não tem o flop ou faltou memória.
 */
bool mao_melhor_combinacao(
    const Mao *mao,
    int assento,
    PokerCard saida[5],
    PokerHandValue *valor
);

#endif
