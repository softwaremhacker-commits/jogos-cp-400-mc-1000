# BUSTOUT MC-1000

Conversão homebrew do clássico do **CP 400 Color / TRS-80 Color
Computer** **Super Bustout** (Tandy 26-3056, 1981; cartucho de 4 KB, máquina de 16 KB), recriada do zero em C para o **CCE
MC-1000** (z88dk, alvo `+mc1000`): quebrar **três paredes de blocos** com bola e raquete no modo com **gravidade**: a bola é puxada para baixo e a raquete também sobe e desce para encontrá-la e bater forte. Implementação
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

- **5 bolas** e **3 paredes** de 60 blocos (10×6). Pontos por fileira, de cima para baixo: 60/50/40/30/20/10; parede limpa vale **+250**.
- **Gravidade:** a bola acelera para baixo; rebater **subindo com a raquete** dá o impulso forte para alcançar o topo. O ângulo sai da zona de impacto na raquete.
- Parede 2: fileira do topo aguenta 2 pancadas; parede 3: as duas de cima. Vencidas as três, recomeça mais rápido e com **1 bola extra**.
- Recorde guardado enquanto o programa estiver ligado; telas de
  título e fim de jogo; som AY original.

## Controles

Quem começa escolhe o modo, porque a tecla **Q é eletricamente
o mesmo ponto do "baixo" do joystick 1** (linha Y1: sobe=I,
desce=Q, esquerda=Y, direita=1, fogo=9). Não misture os modos
no meio da partida.

| Ação | Teclado (começar por `M`/espaço) | Joystick 1 (começar pelo fogo) |
|---|---|---|
| Jogar | `O`/`P` move, `Q` sobe e `A` desce a raquete, `M`/espaço lança a bola | joystick nas 4 direções, fogo lança |
| Título/fim: começar/voltar | `M` ou espaço | botão de fogo (ou `9`) |

Se o joystick de tela do MAME4droid não responder mesmo
começando pelo fogo, confira nas configurações da máquina a
opção **"JOYSTICK A (P1) keyboard mapping" = On**.

## Como carregar no MAME4droid Current (Android)

Arquivo principal: **`bustout.wav`**.

1. Copie `bustout.wav` para **`MAME4droid/roms`** (nome exato,
   sem sufixo `(1)`), ao lado do `mc1000.zip`.
2. Inicie o **MC-1000 vazio** até o prompt `OK` do BASIC.
3. Menu do MAME (**START+COIN**, máquina rodando) → **File
   Manager → Cassette** → selecione `bustout.wav`.
4. **Tape Control → Rewind**.
5. Digite **`TLOAD`** e Enter (tela parada escutando é normal).
6. **Tape Control → Play** e aguarde carregar.
7. Comece com **`M`** (teclado) ou **fogo** (joystick).

Reserva: `bustout-basic.wav`, monte igual, rebobine, **`LOAD`**,
Play e, no `OK`, **`RUN`**. O `.cas` é para outros emuladores.

## Arquivos

- `src/bustout.c` — fonte completo e original (833 linhas).
- `bustout.bin` / `.cas` / `.wav` — principal (modo de jogo/
  TLOAD, 9,266 bytes; BSS termina em `0x2532`, folga de
  6,862 bytes até `0x3FFF` nos 16 KB da máquina base).
- `bustout-basic.bin` / `.cas` / `.wav` — reserva `LOAD`+`RUN`
  (9,019 bytes, também dentro dos 16 KB).
- `bustout-v1.zip` — pacote com o WAV principal.
- `bustout.map` / `bustout-basic.map` — símbolos do build.
- `build.sh`, `tests/smoke_z80.py`, `preview.png`,
  `preview-title.png`.

## Como recompilar

```sh
./build.sh
# equivalente:
zcc +mc1000 -subtype=gaming -create-app -m -O3 -Cz--audio -Cz--fast -o bustout src/bustout.c
zcc +mc1000 -create-app -m -O3 -Cz--audio -Cz--fast -o bustout-basic src/bustout.c
```

## O que foi testado

- Compilação limpa das duas variantes; tamanhos e BSS conferidos
  contra os 16 KB da máquina base.
- Smoke test em emulador Z80 genérico (sem BIOS), matriz do AY
  simulada impondo a direção do reg7 (começando errada de
  propósito): **25/25 verificações** — vídeo CG6, reg7 e
  linhas varridas, variáveis do modo de jogo, vetor IM1 próprio,
  título, início por teclado e por fogo do joystick, controles
  dos dois modos e as regras centrais do jogo (ver
  `tests/smoke_z80.py`). Previews saíram desse teste.
- **Não provado:** carregamento da fita, cores exatas, ritmo e
  teclado/joystick de tela no MAME4droid real — teste do
  Marcelo; foto da tela ajuda se algo parecer errado.

## Limitações declaradas

- Só o modo **com gravidade** e **1 jogador** (o original tinha sem gravidade, até 4 jogadores, mesma quadra/quadras separadas e duplas) — fica como próximo passo se o Marcelo quiser.
- Sem vida extra por pontos; o bônus é por parede e por ciclo de 3 paredes.
- O WAV usa `--fast` (emulador); para MC-1000 real, gerar sem
  `--fast`.
