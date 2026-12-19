# COLOR BASEBALL MC-1000

Conversão homebrew do clássico do **CP 400 Color / TRS-80 Color
Computer** **Color Baseball** (Tandy 26-3095, 1983; cartucho de 8 KB, exige 16 KB), recriada do zero em C para o **CCE
MC-1000** (z88dk, alvo `+mc1000`): beisebol visto de cima, times vermelho e azul: você **arremessa** na parte alta da entrada e **rebate** na parte baixa, em partida de **3 entradas** contra o computador (empate vai para entrada extra). Implementação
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

- **Arremessando:** segure uma direção e aperte o fogo — baixo = bola rápida, cima = bola lenta, esquerda/direita = curva/slider, sem direção = normal (às vezes fora da zona). A CPU rebate com erro conforme o tipo de bola, ou deixa passar.
- **Rebatendo:** a CPU arremessa sozinha; aperte o fogo no **tempo certo** quando a bola chega ao home. Tempo perfeito pode virar **home run**; bom contato dá simples/dupla/tripla; contato fraco pode ser defendido (out); cedo/tarde demais é foul ou swing strike. Deixar passar: strike se estiver na zona, bola se estiver fora.
- Contagem completa: **4 bolas = walk** (com avanço forçado), **3 strikes = out**, **3 outs** viram a metade da entrada. Corredores avançam pelas bases e o placar mostra CPU × você, entrada, bolas/strikes/outs.
- Recorde guardado enquanto o programa estiver ligado; telas de
  título e fim de jogo; som AY original.

## Controles

Quem começa escolhe o modo, porque a tecla **Q é eletricamente
o mesmo ponto do "baixo" do joystick 1** (linha Y1: sobe=I,
desce=Q, esquerda=Y, direita=1, fogo=9). Não misture os modos
no meio da partida.

| Ação | Teclado (começar por `M`/espaço) | Joystick 1 (começar pelo fogo) |
|---|---|---|
| Jogar | direção + `M`/espaço arremessa (tipo da bola) e rebate (tempo do swing) | joystick direção + fogo |
| Título/fim: começar/voltar | `M` ou espaço | botão de fogo (ou `9`) |

Se o joystick de tela do MAME4droid não responder mesmo
começando pelo fogo, confira nas configurações da máquina a
opção **"JOYSTICK A (P1) keyboard mapping" = On**.

## Como carregar no MAME4droid Current (Android)

Arquivo principal: **`color-baseball.wav`**.

1. Copie `color-baseball.wav` para **`MAME4droid/roms`** (nome exato,
   sem sufixo `(1)`), ao lado do `mc1000.zip`.
2. Inicie o **MC-1000 vazio** até o prompt `OK` do BASIC.
3. Menu do MAME (**START+COIN**, máquina rodando) → **File
   Manager → Cassette** → selecione `color-baseball.wav`.
4. **Tape Control → Rewind**.
5. Digite **`TLOAD`** e Enter (tela parada escutando é normal).
6. **Tape Control → Play** e aguarde carregar.
7. Comece com **`M`** (teclado) ou **fogo** (joystick).

Reserva: `color-baseball-basic.wav`, monte igual, rebobine, **`LOAD`**,
Play e, no `OK`, **`RUN`**. O `.cas` é para outros emuladores.

## Arquivos

- `src/color-baseball.c` — fonte completo e original (852 linhas).
- `color-baseball.bin` / `.cas` / `.wav` — principal (modo de jogo/
  TLOAD, 9,656 bytes; BSS termina em `0x26B8`, folga de
  6,472 bytes até `0x3FFF` nos 16 KB da máquina base).
- `color-baseball-basic.bin` / `.cas` / `.wav` — reserva `LOAD`+`RUN`
  (9,409 bytes, também dentro dos 16 KB).
- `color-baseball-v1.zip` — pacote com o WAV principal.
- `color-baseball.map` / `color-baseball-basic.map` — símbolos do build.
- `build.sh`, `tests/smoke_z80.py`, `preview.png`,
  `preview-title.png`.

## Como recompilar

```sh
./build.sh
# equivalente:
zcc +mc1000 -subtype=gaming -create-app -m -O3 -Cz--audio -Cz--fast -o color-baseball src/color-baseball.c
zcc +mc1000 -create-app -m -O3 -Cz--audio -Cz--fast -o color-baseball-basic src/color-baseball.c
```

## O que foi testado

- Compilação limpa das duas variantes; tamanhos e BSS conferidos
  contra os 16 KB da máquina base.
- Smoke test em emulador Z80 genérico (sem BIOS), matriz do AY
  simulada impondo a direção do reg7 (começando errada de
  propósito): **20/20 verificações** — vídeo CG6, reg7 e
  linhas varridas, variáveis do modo de jogo, vetor IM1 próprio,
  título, início por teclado e por fogo do joystick, controles
  dos dois modos e as regras centrais do jogo (ver
  `tests/smoke_z80.py`). Previews saíram desse teste.
- **Não provado:** carregamento da fita, cores exatas, ritmo e
  teclado/joystick de tela no MAME4droid real — teste do
  Marcelo; foto da tela ajuda se algo parecer errado.

## Limitações declaradas

- **3 entradas** (o original joga 9), sem nomes/médias editáveis dos jogadores, sem roubo de base/slide, sem defesa manual dos jogadores de campo e sem 2 jogadores.
- O resultado da rebatida sai do tempo do swing com sorteio; corredores avançam automaticamente.
- O WAV usa `--fast` (emulador); para MC-1000 real, gerar sem
  `--fast`.
