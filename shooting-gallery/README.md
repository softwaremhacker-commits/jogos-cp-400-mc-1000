# SHOOTING GALLERY MC-1000

Conversão homebrew do clássico do **CP 400 Color / TRS-80 Color
Computer** **Shooting Gallery** (Tandy 26-3088, 1982, Datasoft; exige 16 KB), recriada do zero em C para o **CCE
MC-1000** (z88dk, alvo `+mc1000`): galeria de tiro de parque de diversões: fileiras de **corujas, patos, coelhos e rostos** desfilando, com **balas limitadas**. Implementação
**original** das regras publicamente descritas — nenhuma ROM foi
baixada e nenhum código, desenho ou som do original foi copiado.
Sequência 01 do conjunto **CP 400 - MC 1000**, pedido de Marcelo
Coelho Silva em 2026-12-18.

**Crédito: Preparado pelo Dr. Marcelo Coelho Silva, advogado
OAB-ES 28266.**

Motor dos portes provados no aparelho: modo de jogo do MC-1000,
IRQ própria de 368 Hz só contando ticks, matriz do AY-3-8910
direta (registrador de direção reescrito a cada varredura),
modo de entrada escolhido por quem começa, desenho incremental
sem apagar a tela, temporização compensada por dt, página de
variáveis do modo de jogo reinicializada com placar espelhado e
serviços de IRQ da ROM **não** encadeados.

## Vídeo: CG6 do MC6847

O CP 400/CoCo usa o mesmo **MC6847** do MC-1000, e o original
roda em gráfico colorido de 128×192: aqui é o **CG6 (128×192,
4 cores, VRAM em `0x8000`, porta `0x80 = 0x98`, CSS=0:
verde/amarelo/azul/vermelho)** — sem mistura de texto com
blocos semigráficos; placar e mensagens são desenhados na
própria VRAM gráfica com fonte 3×5 original.

## Modo de jogo do MC-1000

- Fita principal `-subtype=gaming` (**TLOAD**, origem `0x0100`,
  entrada `0x0200`); página `0x0100`–`0x01FF` reinicializada
  (música/shape desligados, ganchos `RET`, placar espelhado em
  `MC_SCOREA`/`MC_SCOREB` em dezenas).
- IRQ da ROM não encadeada; entrada, som e desenho diretos.
- Versão BASIC (`LOAD` + `RUN`) é reserva, mesmo código.

## O jogo

- Pontos: coruja **10**, pato **20**, coelho **30**, rosto sorrindo **40**, olho-de-boi **50** (inverte o sentido de todas as fileiras), diamante **60** e **+4 balas**.
- **Cuidado com o rosto carrancudo:** 0 pontos, bala gasta e **nasce um coelho** a mais. O rosto alterna a expressão a cada poucos segundos.
- Rodada 1 com **40 balas** para 32 alvos; cada rodada tem **2 balas a menos**, até o mínimo de **26**. Sem balas com alvo na tela, fim de jogo.
- Limpar tudo: **bônus de 30 por bala restante** e o **urso de bônus** atravessa a tela com 20 balas — cada acerto vale **100**, inverte o urso e o acelera, até ele sair e começar a rodada seguinte.
- Recorde guardado enquanto o programa estiver ligado; telas de
  título e fim de jogo; som AY original.

## Controles

Quem começa escolhe o modo, porque a tecla **Q é eletricamente
o mesmo ponto do "baixo" do joystick 1** (linha Y1: sobe=I,
desce=Q, esquerda=Y, direita=1, fogo=9). Não misture os modos
no meio da partida.

| Ação | Teclado (começar por `M`/espaço) | Joystick 1 (começar pelo fogo) |
|---|---|---|
| Jogar | `O`/`P` move a arma, `M`/espaço atira | joystick esquerda/direita, fogo atira |
| Título/fim: começar/voltar | `M` ou espaço | botão de fogo (ou `9`) |

Se o joystick de tela do MAME4droid não responder mesmo
começando pelo fogo, confira nas configurações da máquina a
opção **"JOYSTICK A (P1) keyboard mapping" = On**.

## Como carregar no MAME4droid Current (Android)

Arquivo principal: **`shooting-gallery.wav`**.

1. Copie `shooting-gallery.wav` para **`MAME4droid/roms`** (nome exato,
   sem sufixo `(1)`), ao lado do `mc1000.zip`.
2. Inicie o **MC-1000 vazio** até o prompt `OK` do BASIC.
3. Menu do MAME (**START+COIN**, máquina rodando) → **File
   Manager → Cassette** → selecione `shooting-gallery.wav`.
4. **Tape Control → Rewind**.
5. Digite **`TLOAD`** e Enter (tela parada escutando é normal).
6. **Tape Control → Play** e aguarde carregar.
7. Comece com **`M`** (teclado) ou **fogo** (joystick).

Reserva: `shooting-gallery-basic.wav`, monte igual, rebobine, **`LOAD`**,
Play e, no `OK`, **`RUN`**. O `.cas` é para outros emuladores.

## Arquivos

- `src/shooting-gallery.c` — fonte completo e original (851 linhas).
- `shooting-gallery.bin` / `.cas` / `.wav` — principal (modo de jogo/
  TLOAD, 10,475 bytes; BSS termina em `0x29EB`, folga de
  5,653 bytes até `0x3FFF` nos 16 KB da máquina base).
- `shooting-gallery-basic.bin` / `.cas` / `.wav` — reserva `LOAD`+`RUN`
  (10,228 bytes, também dentro dos 16 KB).
- `shooting-gallery-v1.zip` — pacote com o WAV principal.
- `shooting-gallery.map` / `shooting-gallery-basic.map` — símbolos do build.
- `build.sh`, `tests/smoke_z80.py`, `preview.png`,
  `preview-title.png`.

## Como recompilar

```sh
./build.sh
# equivalente:
zcc +mc1000 -subtype=gaming -create-app -m -O3 -Cz--audio -Cz--fast -o shooting-gallery src/shooting-gallery.c
zcc +mc1000 -create-app -m -O3 -Cz--audio -Cz--fast -o shooting-gallery-basic src/shooting-gallery.c
```

## O que foi testado

- Compilação limpa das duas variantes; tamanhos e BSS conferidos
  contra os 16 KB da máquina base.
- Smoke test em emulador Z80 genérico (sem BIOS), matriz do AY
  simulada impondo a direção do reg7 (começando errada de
  propósito): **21/21 verificações** — vídeo CG6, reg7 e
  linhas varridas, variáveis do modo de jogo, vetor IM1 próprio,
  título, início por teclado e por fogo do joystick, controles
  dos dois modos e as regras centrais do jogo (ver
  `tests/smoke_z80.py`). Previews saíram desse teste.
- **Não provado:** carregamento da fita, cores exatas, ritmo e
  teclado/joystick de tela no MAME4droid real — teste do
  Marcelo; foto da tela ajuda se algo parecer errado.

## Limitações declaradas

- 32 alvos por rodada (o manual do original fala em 43 contando todas as fileiras dele) e 1 bala por vez na tela.
- Sem os eventos-surpresa das rodadas altas do original (a partir da rodada 10).
- O WAV usa `--fast` (emulador); para MC-1000 real, gerar sem
  `--fast`.
