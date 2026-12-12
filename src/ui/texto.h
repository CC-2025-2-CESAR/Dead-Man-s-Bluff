#ifndef TEXTO_H
#define TEXTO_H

#include "raylib.h"

/*
 * Texto do jogo na fonte Lato (assets/fonts/Lato-Regular.ttf e
 * Lato-Bold.ttf). As funções recebem posição e tamanho no desenho lógico,
 * como DrawText e MeasureText, e põem as letras na mesma faixa da fonte
 * padrão da raylib, que o jogo usava antes: as maiúsculas e as minúsculas
 * têm a mesma altura de antes, e só a largura muda (a Lato é mais estreita).
 *
 * Por dentro, cada tamanho de texto ganha um atlas da fonte no tamanho em
 * pixels da janela real, e cada letra cai num pixel inteiro da janela, para
 * a letra sair nítida em qualquer resolução. Sem os arquivos da fonte, ou se
 * ela não carregar, o texto volta para a fonte padrão da raylib; sem o
 * negrito, os títulos saem na fonte normal.
 */

/** A partir deste tamanho, texto_desenhar e texto_medir usam o negrito: são os títulos. */
#define TEXTO_TAMANHO_DOS_TITULOS 26

/** Lê os arquivos da fonte. Chamar depois de InitWindow. */
void texto_iniciar(void);

/** Libera os atlas e os arquivos da fonte. Chamar antes de CloseWindow. */
void texto_encerrar(void);

/**
 * Avisa que um quadro começou e passa a escala do desenho lógico para a
 * janela real, a mesma da câmera do quadro. Quando a escala muda (outra
 * resolução, tela cheia), os atlas são refeitos no tamanho novo.
 *
 * @param escala pixels da janela por pixel do desenho lógico.
 * @param deslocamento posição, na janela, do canto de cima à esquerda do desenho.
 */
void texto_comecar_quadro(float escala, Vector2 deslocamento);

/**
 * Como DrawText: (x, y) é o canto de cima à esquerda do texto, e tamanho é a
 * altura da linha (abaixo de 10, vale 10). De TEXTO_TAMANHO_DOS_TITULOS para
 * cima, sai em negrito.
 */
void texto_desenhar(const char *texto, int x, int y, int tamanho, Color cor);

/** Como MeasureText: a largura que texto_desenhar ocupa com o mesmo texto e tamanho. */
int texto_medir(const char *texto, int tamanho);

/** Como texto_desenhar, sempre em negrito (rótulos de botão). */
void texto_desenhar_negrito(const char *texto, int x, int y, int tamanho, Color cor);

/** A largura que texto_desenhar_negrito ocupa. */
int texto_medir_negrito(const char *texto, int tamanho);

#endif
