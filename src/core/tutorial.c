#include "core/tutorial.h"

#include <stddef.h>

/** Só decide as cartas que ninguém vê; as que aparecem estão em CARTAS_DA_MAO. */
#define SEMENTE_DO_TUTORIAL 1u

/*
 * As cartas da mão, na ordem em que saem do baralho. O jogador é o dealer e
 * recebe a primeira. Ele tem um par de valetes no flop e dois pares no turn; o
 * adversário tem um par de reis do flop até o fim.
 */
static const PokerCard CARTAS_DA_MAO[] = {
    /* jogador, adversário, jogador, adversário */
    {14, POKER_SPADES}, {13, POKER_DIAMONDS}, {11, POKER_SPADES}, {9, POKER_DIAMONDS},
    /* queimada e flop */
    {3, POKER_DIAMONDS}, {11, POKER_DIAMONDS}, {13, POKER_CLUBS}, {4, POKER_SPADES},
    /* queimada e turn */
    {6, POKER_HEARTS}, {14, POKER_HEARTS},
    /* queimada e river */
    {9, POKER_CLUBS}, {8, POKER_CLUBS}
};

/** O que o adversário faz em cada vez dele, do pré-flop ao river. */
static const PokerAction ROTEIRO_DO_ADVERSARIO[] = {
    {POKER_CHECK, 0},                  /* pré-flop: o jogador igualou o blind */
    {POKER_CHECK, 0}, {POKER_CALL, 0}, /* flop: passa e paga a aposta do jogador */
    {POKER_BET, 100}, {POKER_CALL, 0}, /* turn: aposta e paga o aumento do jogador */
    {POKER_CHECK, 0}                   /* river */
};

#define ACOES_NO_ROTEIRO ((int)(sizeof ROTEIRO_DO_ADVERSARIO / sizeof ROTEIRO_DO_ADVERSARIO[0]))

/*
 * Os textos contam o que as cartas, o roteiro e as regras fazem. Quem mudar um
 * deles confere os outros: tests/test_tutorial.c joga o tutorial inteiro e
 * verifica o que cada passo afirma sobre a mesa.
 */
static const TutorialPasso PASSOS[] = {
    {
        .tarefa = TUTORIAL_LER,
        .destaque = DESTAQUE_NENHUM,
        .titulo = "BEM-VINDO À MESA",
        .texto = "Esta é uma mão de treino, com as cartas já combinadas. Nada aqui mexe no seu jogo salvo. "
                 "Leia cada caixa e faça o que ela pede. Para sair antes do fim, use MENU ou ESC."
    },
    {
        .tarefa = TUTORIAL_LER,
        .destaque = DESTAQUE_FICHAS,
        .titulo = "SUAS FICHAS",
        .texto = "Ganhe todas as fichas do adversário e você passa para o próximo. São três, cada um com mais "
                 "fichas que o anterior. Quem vence os três é o campeão."
    },
    {
        .tarefa = TUTORIAL_LER,
        .destaque = DESTAQUE_SUAS_CARTAS,
        .titulo = "SUAS DUAS CARTAS",
        .texto = "Só você vê estas duas. Mais cinco vão abrir na mesa, e elas valem para os dois. Ganha quem "
                 "montar a melhor mão de cinco cartas com as sete."
    },
    {
        .tarefa = TUTORIAL_LER,
        .destaque = DESTAQUE_POTE,
        .titulo = "O POTE",
        .texto = "O que cada um aposta fica na frente dele e vem para o pote no fim da rodada. Quem ganha a mão "
                 "leva tudo. Cada mão já começa com uma aposta obrigatória, o blind, que sobe com o tempo."
    },
    {
        .tarefa = TUTORIAL_PASSAR_OU_PAGAR,
        .destaque = DESTAQUE_TAREFA,
        .titulo = "IGUALE A APOSTA",
        .texto = "O blind dele é o dobro do seu. Clique em IGUALAR, ou aperte C, para completar a diferença e "
                 "ver as cartas da mesa. DESISTIR seria largar a mão e perder o que já apostou."
    },
    {
        .tarefa = TUTORIAL_LER,
        .destaque = DESTAQUE_CARTAS_DA_MESA,
        .titulo = "O FLOP",
        .texto = "Abriram as três primeiras cartas. O valete da mesa faz par com o seu: você tem um par de "
                 "valetes. MELHOR MÃO ATUAL mostra as suas cinco melhores cartas e o nome da mão."
    },
    {
        .tarefa = TUTORIAL_VER_CARTILHA,
        .destaque = DESTAQUE_TAREFA,
        .titulo = "QUEM GANHA DE QUEM",
        .texto = "O botão MÃOS, ou a tecla M, abre a cartilha: todas as mãos do pôquer, da mais forte para a "
                 "mais fraca. Abra, veja onde está o seu par e feche.",
        .texto_na_tela = "A etiqueta SUA MÃO marca a mão que você tem agora. Para voltar ao tutorial, clique em "
                         "VOLTAR À MESA."
    },
    {
        .tarefa = TUTORIAL_APOSTAR,
        .destaque = DESTAQUE_TAREFA,
        .titulo = "SUA VEZ DE APOSTAR",
        .texto = "Ele passou: ninguém apostou nesta rodada. Escolha o valor na barra, ou com - e +, e clique em "
                 "APOSTAR, ou aperte R. Para seguir na mão, ele vai ter que igualar. ALL-IN apostaria tudo.",
        .aposta_maxima = 200
    },
    {
        .tarefa = TUTORIAL_LER,
        .destaque = DESTAQUE_CARTAS_DA_MESA,
        .titulo = "O TURN",
        .texto = "A quarta carta é um ás e faz par com o seu. Agora você tem dois pares. Mas desta vez foi ele "
                 "quem apostou. Será que ele tem coisa melhor?"
    },
    {
        .tarefa = TUTORIAL_TRAPACEAR,
        .destaque = DESTAQUE_TAREFA,
        .titulo = "HORA DE TRAPACEAR",
        .texto = "Dá para descobrir. O botão da máscara, ou a tecla T, abre as trapaças. Clique nele.",
        .texto_na_tela = "Cada trapaça tem um preço e um risco. Escolha o CÚMPLICE, que espia as cartas do "
                         "adversário, e clique em USAR.",
        .texto_no_risco = "Esta é a chance de o dealer perceber. No tutorial o resultado já está combinado, e "
                          "esta vai dar certo: clique em CONTINUAR.",
        .trapaca = PEDIDO_CUMPLICE,
        .descoberta = false
    },
    {
        .tarefa = TUTORIAL_LER,
        .destaque = DESTAQUE_SUSPEITA,
        .titulo = "A SUSPEITA",
        .texto = "Deu certo, mas cada trapaça deixa a mesa mais desconfiada. Quanto mais cheia esta barra, maior "
                 "a chance de te pegarem na próxima. Ela recomeça quando você muda de adversário."
    },
    {
        .tarefa = TUTORIAL_APOSTAR,
        .destaque = DESTAQUE_TAREFA,
        .titulo = "AUMENTE A APOSTA",
        .texto = "O cúmplice contou que ele só tem um par, e dois pares ganham de um par. Clique em AUMENTAR, ou "
                 "aperte R: você iguala a aposta dele e ainda põe mais fichas em cima.",
        .aposta_maxima = 600
    },
    {
        .tarefa = TUTORIAL_TRAPACEAR,
        .destaque = DESTAQUE_TAREFA,
        .titulo = "E QUANDO DÁ ERRADO?",
        .texto = "O river, a última carta, não mudou nada: você continua na frente. Antes de fechar a mão, veja o "
                 "outro lado das trapaças: use o CÚMPLICE mais uma vez.",
        .texto_na_tela = "O preço e o risco do CÚMPLICE subiram desde a primeira vez. Escolha e use assim mesmo.",
        .texto_no_risco = "Desta vez o dealer vai ver. Clique em CONTINUAR.",
        .trapaca = PEDIDO_CUMPLICE,
        .descoberta = true
    },
    {
        .tarefa = TUTORIAL_PUXAR_GATILHO,
        .destaque = DESTAQUE_TAREFA,
        .titulo = "A ROLETA RUSSA",
        .texto = "Quem é pego encara o revólver do dealer. Num jogo de verdade, morrer aqui acaba com a partida e "
                 "apaga o jogo salvo. No tutorial a arma sempre falha: clique em ENCARAR O CANO."
    },
    {
        .tarefa = TUTORIAL_LER,
        .destaque = DESTAQUE_SUSPEITA,
        .titulo = "VOCÊ SOBREVIVEU",
        .texto = "A suspeita volta ao começo, mas o tambor fica com uma bala a mais. Ficar sem fichas também leva "
                 "à roleta: quem sobrevive volta com fichas novas."
    },
    {
        .tarefa = TUTORIAL_PASSAR_OU_PAGAR,
        .destaque = DESTAQUE_TAREFA,
        .titulo = "FECHE A MÃO",
        .texto = "Ele passou, e sem aposta para igualar o botão vira PASSAR, que não custa nada. Clique nele, ou "
                 "aperte C, e os dois mostram as cartas."
    },
    {
        .tarefa = TUTORIAL_LER,
        .destaque = DESTAQUE_MESA,
        .titulo = "VOCÊ GANHOU A MÃO",
        .texto = "Seus dois pares, de ases e valetes, ganham do par de reis dele, e o pote é seu. Agora é com "
                 "você: aposte bem, trapaceie com cuidado e boa sorte."
    }
};

#define TOTAL_DE_PASSOS ((int)(sizeof PASSOS / sizeof PASSOS[0]))

bool tutorial_iniciar(Tutorial *tutorial, Partida *partida)
{
    if (tutorial == NULL || partida == NULL) {
        return false;
    }

    *tutorial = (Tutorial){0};
    return partida_iniciar_com_cartas(
        partida,
        SEMENTE_DO_TUTORIAL,
        CARTAS_DA_MAO,
        sizeof CARTAS_DA_MAO / sizeof CARTAS_DA_MAO[0]
    );
}

int tutorial_total_de_passos(void)
{
    return TOTAL_DE_PASSOS;
}

const TutorialPasso *tutorial_passo(const Tutorial *tutorial)
{
    if (tutorial == NULL || tutorial->passo < 0 || tutorial->passo >= TOTAL_DE_PASSOS) {
        return NULL;
    }

    return &PASSOS[tutorial->passo];
}

PokerChips tutorial_ajustar_aposta(
    const Tutorial *tutorial,
    const Partida *partida,
    PokerChips atual,
    int passos
)
{
    const TutorialPasso *passo = tutorial_passo(tutorial);
    PokerChips total;

    if (passo == NULL || passo->tarefa != TUTORIAL_APOSTAR) {
        return partida_ajustar_aposta(partida, 0, 0);
    }

    total = partida_ajustar_aposta(partida, atual, passos);
    return total > passo->aposta_maxima ? passo->aposta_maxima : total;
}

PokerStatus tutorial_agir_adversario(Tutorial *tutorial, Partida *partida)
{
    PokerStatus status;

    if (tutorial == NULL || partida == NULL) {
        return POKER_ERR_ARGUMENT;
    }

    if (tutorial->acoes_do_adversario < 0 || tutorial->acoes_do_adversario >= ACOES_NO_ROTEIRO) {
        return POKER_ERR_STATE;
    }

    status = partida_agir_adversario_com(partida, ROTEIRO_DO_ADVERSARIO[tutorial->acoes_do_adversario]);

    if (status == POKER_OK) {
        tutorial->acoes_do_adversario++;
    }

    return status;
}

bool tutorial_fazer(Tutorial *tutorial, Partida *partida, const TutorialEntrada *entrada)
{
    const TutorialPasso *passo = tutorial_passo(tutorial);
    bool cumpriu = false;

    if (passo == NULL || partida == NULL || entrada == NULL ||
        partida->situacao == PARTIDA_VEZ_DO_ADVERSARIO) {
        return false;
    }

    switch (passo->tarefa) {
        case TUTORIAL_LER:
            cumpriu = entrada->continuar;
            break;

        case TUTORIAL_VER_CARTILHA:
            cumpriu = entrada->fechou_cartilha;
            break;

        case TUTORIAL_PASSAR_OU_PAGAR:
            cumpriu = entrada->comando == COMANDO_PASSAR_OU_PAGAR &&
                      partida_comando_jogador(partida, entrada->comando, 0) == POKER_OK;
            break;

        case TUTORIAL_APOSTAR:
            cumpriu = entrada->comando == COMANDO_APOSTAR &&
                      entrada->aposta <= passo->aposta_maxima &&
                      partida_comando_jogador(partida, entrada->comando, entrada->aposta) == POKER_OK;
            break;

        case TUTORIAL_TRAPACEAR:
            cumpriu = entrada->pedido.tipo == passo->trapaca &&
                      partida_combinar_trapaca(partida, passo->trapaca, passo->descoberta) &&
                      partida_trapacear(partida, entrada->pedido, NULL) == POKER_OK;
            break;

        case TUTORIAL_PUXAR_GATILHO:
            cumpriu = entrada->continuar &&
                      partida_combinar_gatilho(partida, false) &&
                      partida_puxar_gatilho(partida);
            break;
    }

    if (cumpriu) {
        tutorial->passo++;
    }

    return cumpriu;
}
