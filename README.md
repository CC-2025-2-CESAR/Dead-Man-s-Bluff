# Dead Man's Bluff

Jogo de pôquer Texas Hold'em para um jogador, inspirado em **007 — Cassino Royale** e desenvolvido em **C com Raylib** para a disciplina de Algoritmos e Estruturas de Dados da CESAR School.

O objetivo é derrotar três adversários em confrontos de um contra um. Além das apostas e dos blefes, é possível marcar cartas, subornar o dealer e usar outras trapaças. Ser descoberto ou ficar sem fichas pode levar à roleta russa.

O projeto utiliza **listas simplesmente encadeadas** no gerenciamento das cartas e **Insertion Sort** na ordenação das cartas. Na mesa, o painel **MELHOR MÃO ATUAL** usa os dois juntos: o avaliador de pôquer escolhe as cinco melhores cartas e o Insertion Sort, sobre a lista encadeada, as organiza da maior para a menor. Os adversários tomam decisões por regras e probabilidades implementadas em C.

## Demonstração

[Assista ao gameplay no YouTube](https://youtu.be/6Yfe091A7YA).

## Equipe e contribuições

| Integrante | Contribuição |
| --- | --- |
| Arthur Filipe Silva dos Reis (afsr) | Núcleo do jogo, torneio, integração dos módulos, salvamento e áudio. |
| Gabriel Peixoto e Silva Ferreira (gpsf) | Trapaças, probabilidades de descoberta, suspeita e roleta russa. |
| Júlia Tenório Calado (jtc) | Regras do pôquer, avaliação das mãos, apostas e definição dos vencedores. |
| Matheus Assis de Souza Jácome (masj) | Interface com Raylib, menus, telas, cartas, fichas e animações. |
| Rafael Almeida Carrilho (rac4) | Baralho, listas encadeadas, ordenação das cartas e IA dos adversários. |

## Como executar

Requisitos: **compilador C11, GNU Make, Raylib 5.5 e pkg-config**. Execute os comandos na raiz do projeto, onde ficam o `Makefile` e a pasta `assets/`.

### Windows — MSYS2 UCRT64

No terminal **MSYS2 UCRT64**, instale as dependências uma vez:

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,make,raylib,pkgconf}
```

Depois, compile e abra o jogo:

```sh
mingw32-make jogo CC=gcc
./build/dead_mans_bluff.exe
```

### Linux / macOS

Com as dependências instaladas:

```sh
make jogo
./build/dead_mans_bluff
```

## Controles

Para aprender a jogar, escolha **Tutorial** no menu: uma mão guiada que explica as apostas, a cartilha, as trapaças e a roleta, sem mexer no jogo salvo.

Todas as ações também podem ser feitas com o **mouse**.

| Tecla | Ação |
| --- | --- |
| W/S ou setas e Enter | Navegar e confirmar nos menus |
| F / C / R / A | Desistir / passar ou pagar / apostar ou aumentar / all-in |
| ↑ / ↓ | Ajustar a aposta de uma em uma ficha; Shift usa passos de um big blind |
| Mouse (seletor de aposta) | Atalhos de 1/2, 3/4 e pote, botões − e +, e barra arrastável com o valor escolhido |
| T | Abrir as trapaças |
| M | Abrir a cartilha das mãos do pôquer (também pelo botão MÃOS) |
| Enter ou Espaço | Avançar após a mão e confirmar a roleta |
| Esc | Voltar |

O progresso é salvo automaticamente. Em **Configurações**, é possível alterar a resolução e os volumes Geral, SFX e Música de 0 a 100.

Para executar os testes automatizados: `make test` (ou `mingw32-make test CC=gcc` no Windows).

## Clareza visual da mesa

Melhorias pontuais de apresentação, sem alterar as regras do pôquer, a IA, o balanceamento, as trapaças e a roleta:

- **Apostas individuais e pote central:** a aposta de cada jogador aparece em fichas à frente dele e segue para o pote do centro quando a rodada termina (ou para o vencedor, ao fim da mão).
- **Blinds, dealer e vez:** rótulos de dealer, small blind e big blind, e destaque de quem joga.
- **MELHOR MÃO ATUAL:** a partir do flop, mostra a categoria e as cinco cartas da melhor combinação do jogador. O avaliador (`poker_evaluate_holdem`) escolhe as cinco cartas; o Insertion Sort (`lista_cartas_ordenar`), aplicado à lista encadeada, as ordena da maior para a menor (`mao_melhor_combinacao`). Nenhuma carta do adversário aparece antes do showdown.
- **Showdown:** as cartas que formam a mão vencedora ficam em destaque, com um texto que explica o resultado.
- **Seletor de aposta:** atalhos de fração do pote, botões − e + e uma barra arrastável, sempre dentro dos limites legais da mesa.

Testes novos: `tests/test_melhor_mao.c` (melhor combinação, ordenação e textos do resultado) e `tests/test_faixa_aposta.c` (faixa de aposta, frações do pote e limites legais). Os dois rodam em `make test`, sem a Raylib.

## Créditos

O texto do jogo usa a fonte [Lato](https://github.com/google/fonts/tree/main/ofl/lato), de Łukasz Dziedzic, sob a SIL Open Font License 1.1. A licença acompanha os arquivos em `assets/fonts/`.
