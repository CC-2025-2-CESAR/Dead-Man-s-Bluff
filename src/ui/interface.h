#ifndef INTERFACE_H
#define INTERFACE_H

#include <stdbool.h>

#include "core/configuracoes.h"
#include "core/eventos.h"
#include "core/partida.h"
#include "core/tutorial.h"

/**
 * Tamanho do desenho, em pixels, que não muda com a resolução da janela. Todas
 * as telas desenham como se a janela tivesse este tamanho, e a interface
 * escala o resultado para a janela real, com faixas nas bordas se a
 * proporção for diferente. Quem desenha telas novas usa estas coordenadas.
 */
#define LARGURA_TELA 1280
#define ALTURA_TELA 720

/** Opções disponíveis na tela inicial. */
typedef enum {
    MENU_CONTINUAR = 0,
    MENU_NOVO_JOGO,
    MENU_TUTORIAL,
    MENU_CONFIGURACOES,
    MENU_SAIR,
    MENU_TOTAL
} OpcaoMenu;

/** Resposta do jogador a uma pergunta de sim ou não. */
typedef enum {
    RESPOSTA_NENHUMA = 0,
    RESPOSTA_SIM,
    RESPOSTA_NAO
} RespostaConfirmacao;

/**
 * O que o jogador fez na tela de configurações em um quadro.
 *
 * movimento: -1 para subir na lista, 1 para descer, 0 se não mexeu.
 * confirmar: pediu para usar a opção destacada. Um clique em uma opção a
 * escolhe e confirma no mesmo quadro.
 * voltar: pediu para voltar ao menu, pelo teclado ou clicando em Voltar.
 * apontada: posição da opção sob o mouse, se ele se moveu ou clicou neste
 * quadro; -1 nos demais casos. Quem recebe passa a destacar essa opção.
 * canal_volume: canal a alterar, ou -1; volume: valor absoluto, ou -1.
 * ajuste_volume: variação pedida pelo teclado, em pontos percentuais.
 */
typedef struct {
    int movimento;
    bool confirmar;
    bool voltar;
    int apontada;
    int canal_volume;
    int volume;
    int ajuste_volume;
} EntradaConfiguracoes;

/**
 * O que o jogador fez na mesa em um quadro. A interface só traduz teclas ou
 * cliques; quem decide o que cada comando significa é o core.
 *
 * comando: ação pedida na vez do jogador, ou COMANDO_NENHUM.
 * ajuste_aposta: -1 para diminuir e 1 para aumentar o valor da aposta, em
 * passos de uma ficha; 0 se não mexeu.
 * continuar: pediu para seguir depois do fim de uma mão ou da partida.
 * voltar: pediu para sair da mesa e voltar ao menu.
 * pedido: trapaça que o jogador pediu, completa (carta da mão ou carta
 * escolhida, se o tipo pede), ou PEDIDO_NENHUM. A interface guia o jogador
 * pelo menu e pelos seletores de carta, e só devolve o pedido quando ele
 * confirma; quem decide se vale é o core (partida_trapacear). Enquanto o menu
 * das trapaças está aberto, os outros campos ficam sem pedido.
 * ajuste_rapido: Shift estava pressionado durante o ajuste; o jogo usa um
 * big blind no lugar de uma ficha.
 * fechou_cartilha: a cartilha das mãos acabou de fechar, neste quadro.
 * definir_aposta e aposta_definida: o jogador escolheu o valor direto, na
 * barra ou num atalho de fração do pote; o jogo o leva para dentro dos
 * limites legais, como qualquer ajuste.
 */
typedef struct {
    ComandoJogador comando;
    int ajuste_aposta;
    bool continuar;
    bool voltar;
    PedidoTrapaca pedido;
    bool ajuste_rapido;
    bool fechou_cartilha;
    bool definir_aposta;
    PokerChips aposta_definida;
} EntradaMesa;

/**
 * Abre a janela do jogo e define a taxa de quadros. A tecla ESC não fecha
 * a janela: quem decide a saída é o jogo.
 */
void interface_iniciar(void);

/** Fecha a janela do jogo. */
void interface_encerrar(void);

/** Indica se o jogador pediu para fechar a janela (botão de fechar). */
bool interface_fechar_solicitado(void);

/** Devolve quantos segundos durou o último quadro. */
double interface_tempo_do_quadro(void);

/**
 * Lê o teclado na tela inicial: W/S ou as setas movem a seleção e
 * ENTER ou ESPAÇO confirmam. Enquanto não há jogo salvo, a opção Continuar
 * não pode ser escolhida e a seleção pula por ela.
 *
 * @param selecionada opção destacada, atualizada quando o jogador navega.
 * @param continuar_disponivel true se há um jogo salvo para continuar.
 * @return true no quadro em que o jogador confirma a opção destacada.
 */
bool interface_menu_atualizar(OpcaoMenu *selecionada, bool continuar_disponivel);

/**
 * Desenha a tela inicial com o título do jogo e o menu.
 *
 * @param selecionada opção que aparece destacada.
 * @param continuar_disponivel true se há um jogo salvo; senão a opção
 * Continuar aparece apagada.
 * @param aviso frase curta que aparece abaixo do menu, ou NULL.
 */
void interface_menu_desenhar(OpcaoMenu selecionada, bool continuar_disponivel, const char *aviso);

/**
 * Lê a resposta do jogador a uma pergunta de sim ou não: ENTER ou ESPAÇO
 * respondem sim, ESC responde não.
 *
 * @return a resposta dada neste quadro, ou RESPOSTA_NENHUMA.
 */
RespostaConfirmacao interface_confirmacao_ler_resposta(void);

/**
 * Desenha uma pergunta de sim ou não, com uma frase de explicação.
 *
 * @param pergunta a pergunta, em destaque.
 * @param detalhe o que acontece se o jogador responder sim.
 */
void interface_confirmacao_desenhar(const char *pergunta, const char *detalhe);

/**
 * Lê o teclado na tela de configurações: W/S ou as setas movem a seleção,
 * ENTER ou ESPAÇO confirmam e ESC volta ao menu. Nos volumes, esquerda/direita
 * ou +/- ajustam em passos de 5; clique e arraste também alteram o valor.
 *
 * @param selecionada opção destacada antes da leitura deste quadro.
 * @return os comandos do quadro.
 */
EntradaConfiguracoes interface_configuracoes_ler_entrada(int selecionada);

/**
 * Desenha a tela de configurações, com resoluções e volumes de 0 a 100.
 *
 * @param configuracoes configurações em uso; a resolução atual aparece marcada.
 * @param selecionada resolução (0..RESOLUCOES_TOTAL-1) ou volume
 * (RESOLUCOES_TOTAL + CanalVolume) destacado.
 */
void interface_configuracoes_desenhar(const Configuracoes *configuracoes, int selecionada);

/**
 * Indica se uma resolução cabe no monitor onde a janela está. A janela em
 * tamanho fixo precisa caber com a barra de título; a tela cheia sempre
 * cabe.
 *
 * @param resolucao resolução a conferir.
 * @return true se pode ser usada neste monitor.
 */
bool interface_resolucao_cabe(Resolucao resolucao);

/**
 * Passa a janela para a resolução pedida: muda o tamanho e a centraliza no
 * monitor, ou liga a tela cheia sem bordas. O desenho se ajusta sozinho ao
 * novo tamanho.
 *
 * @param resolucao resolução a usar.
 * @return true se a janela mudou ou já estava assim; false, sem alterar nada,
 * se a resolução não cabe no monitor.
 */
bool interface_aplicar_resolucao(Resolucao resolucao);

/**
 * Lê o que o jogador fez na mesa neste quadro. Hoje: F desiste, C passa ou
 * paga, R aposta ou aumenta, A vai all-in, as setas para cima e para baixo
 * ajustam a aposta de uma em uma ficha (segurar repete; Shift usa um big
 * blind), ENTER ou ESPAÇO continuam e ESC volta ao menu. T abre as
 * telas das trapaças (só na vez do jogador): 1 a 5, as setas e ENTER escolhem
 * entre as cinco; o suborno abre três serviços (1 a 3); marcar e a manga pedem
 * a carta da mão (1 ou 2), e o suborno de carta, uma das 52 numa grade (setas
 * e ENTER). Antes de cada trapaça aparece a chance de ser descoberto, com
 * CONTINUAR (ENTER) e RECUAR (ESC); ESC volta um passo ou fecha. Depois de uma
 * trapaça ou da roleta, um aviso fica por cima da mesa até ENTER, ESC ou um
 * clique. M, como o botão MÃOS no alto da mesa, abre a cartilha das mãos do
 * pôquer: 1 a 9 ou as setas escolhem a mão, e ESC, M ou um clique fora dela a
 * fecham. Tudo isso também se faz com cliques.
 *
 * @return os comandos do quadro.
 */
EntradaMesa interface_mesa_ler_entrada(void);

/**
 * Indica se há algo por cima da mesa esperando o jogador: a cartilha das
 * mãos, a carta marcada ampliada ou o aviso de uma trapaça ou da roleta.
 * Enquanto isso, a partida não anda.
 */
bool interface_mesa_modal_aberto(void);

/**
 * Recebe um evento do jogo, na ordem em que aconteceu, para animar ou
 * registrar. A interface não precisa ler o estado do motor para descobrir o
 * que mudou: os eventos dizem isso (ver core/eventos.h).
 *
 * @param evento evento retirado da fila da partida.
 */
void interface_mesa_registrar_evento(const EventoJogo *evento);

/** Esquece os eventos já recebidos e desliga o guia, ao começar uma partida nova. */
void interface_mesa_limpar_eventos(void);

/**
 * Liga o guia do tutorial: a partir do próximo desenho, a mesa mostra a caixa
 * com o texto do passo, escurece o que ele não usa e contorna o botão que ele
 * pede. Enquanto o guia está ligado, só o que o passo pede funciona, além de
 * MÃOS e MENU; os outros botões e as outras trapaças aparecem apagados. A
 * caixa espera a vez do adversário, as animações e os avisos passarem. Nos
 * passos de ler, ela tem um botão, e ENTER, ESPAÇO ou o clique nele viram
 * EntradaMesa.continuar.
 *
 * Chame a cada quadro, antes de interface_mesa_desenhar.
 *
 * @param passo passo atual (ver core/tutorial.h), ou NULL para desligar. Os
 * textos dele precisam continuar valendo enquanto o guia está ligado.
 * @param numero posição do passo, a partir de 1.
 * @param total quantos passos há.
 */
void interface_mesa_guiar(const TutorialPasso *passo, int numero, int total);

/**
 * Desenha a mesa com o estado atual da partida. A interface só lê a partida
 * e nunca a altera.
 *
 * @param partida partida em andamento.
 * @param aposta_escolhida total de aposta que o jogador está ajustando, ou 0
 * se ele não pode apostar agora.
 */
void interface_mesa_desenhar(const Partida *partida, PokerChips aposta_escolhida);

#endif
