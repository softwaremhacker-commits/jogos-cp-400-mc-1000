#!/usr/bin/env python3
"""Smoke test COLOR BASEBALL num emulador Z80 generico (sem BIOS):
carrega em 0x0100, entra 0x0200 (gaming/TLOAD), simula AY
impondo direcao do reg7 (comeca errada de proposito), porta
0x80 e IRQ 368 Hz; variaveis lidas pelo .map. Matriz:
Y1: A=01 I=02 Q=04 Y=08 1=10 9/fogo=20; Y0:P=04 Y7:O=02
Y5:M=02 Y4:espaco=08."""
import re, sys
import z80
BIN = sys.argv[1] if len(sys.argv) > 1 else "color-baseball"
PPM = sys.argv[2] if len(sys.argv) > 2 else "/tmp/color-baseball-screen.ppm"
symbols = {}
for line in open(BIN + ".map"):
    mm = re.match(r"(_\w+)\s+=\s+\$([0-9A-Fa-f]+)", line)
    if mm: symbols[mm.group(1)] = int(mm.group(2), 16)

class Sim:
    def __init__(self):
        self.m = z80.Z80Machine()
        self.m.set_memory_block(0x0100, open(BIN, "rb").read())
        self.m.set_memory_block(0x0038, bytes([0xC3,0x3B,0x00,0xED,0x4D]))
        self.m.pc = 0x0200; self.m.sp = 0x3FFF
        self.ay_reg = 0; self.ay_regs = [0]*16; self.ay_regs[7] = 0xFF
        self.keylatch = 0xFF; self.video_mode = None
        self.pressed = {line: 0 for line in range(8)}
        self.reg7_writes = 0; self.latches_seen = set()
        self.direction_violations = 0
        self.m.set_output_callback(self.on_output)
        self.m.set_input_callback(self.on_input)
    def on_output(self, port, value):
        port &= 0xFF
        if port == 0x80: self.video_mode = value
        elif port == 0x20: self.ay_reg = value & 0x0F
        elif port == 0x60:
            reg = self.ay_reg
            if reg == 7: self.reg7_writes += 1
            if reg == 14:
                if self.ay_regs[7] & 0x40:
                    self.keylatch = value; self.latches_seen.add(value)
                else: self.direction_violations += 1
            self.ay_regs[reg] = value
    def on_input(self, port):
        port &= 0xFF
        if port == 0x40:
            if self.ay_reg == 15:
                if self.ay_regs[7] & 0x80:
                    self.direction_violations += 1
                    return self.ay_regs[15]
                data = 0xFF
                for line, mask in self.pressed.items():
                    if not (self.keylatch >> line) & 1: data &= ~mask
                return data & 0xFF
            return self.ay_regs[self.ay_reg]
        return 0xFF
    def run(self, sec, sample=None):
        for i in range(int(sec*368)):
            self.m.ticks_to_stop = 3579545//368
            self.m.run(); self.m.on_handle_active_int()
            if sample is not None and i % 6 == 0: sample(self)
    def press(self, line, mask, sec=0.3):
        self.pressed[line] = mask; self.run(sec)
        self.pressed[line] = 0; self.run(0.3)
    def hold(self, line, mask, sec):
        self.pressed[line] = mask; self.run(sec); self.pressed[line] = 0
    def var(self, name):
        a = symbols[name]
        v = self.m.memory[a] | (self.m.memory[a+1] << 8)
        return v - 0x10000 if v & 0x8000 else v
    def varu(self, name):
        a = symbols[name]
        return self.m.memory[a] | (self.m.memory[a+1] << 8)
    def poke(self, name, value):
        a = symbols[name]
        self.m.memory[a] = value & 0xFF
        self.m.memory[a+1] = (value >> 8) & 0xFF
    def colors(self):
        counts = [0,0,0,0]
        for i in range(0x8000, 0x8000+6144):
            b = self.m.memory[i]
            for shift in (6,4,2,0): counts[(b>>shift)&3] += 1
        return counts
    def pixel(self, x, y):
        b = self.m.memory[0x8000 + y*32 + (x>>2)]
        return (b >> (6-(x&3)*2)) & 3

def save_images(sim, ppm_path, png="preview.png"):
    palette = [(0,200,0),(240,220,0),(0,60,220),(220,30,30)]
    with open(ppm_path,"wb") as f:
        f.write(b"P6\n128 192\n255\n")
        for y in range(192):
            for x in range(128): f.write(bytes(palette[sim.pixel(x,y)]))
    try:
        from PIL import Image
    except ImportError:
        return False
    img = Image.new("RGB",(128,192))
    img.putdata([palette[sim.pixel(x,y)] for y in range(192) for x in range(128)])
    img.resize((512,768), Image.NEAREST).save(png)
    return True

checks = []
def check(name, ok, detail=""):
    checks.append(ok); print(("OK  " if ok else "FALHA"), name, detail)
def start_keyboard():
    sim = Sim(); sim.run(2); sim.press(5,0x02); sim.run(0.5); return sim
def common_title(sim):
    check("video CG6 (porta 0x80=0x98)", sim.video_mode == 0x98, hex(sim.video_mode or 0))
    check("reg7 titulo IOA saida/IOB entrada", (sim.ay_regs[7]&0xC0)==0x40, hex(sim.ay_regs[7]))
    check("sem violacao direcao AY", sim.direction_violations==0, str(sim.direction_violations))
    check("linhas Y0/Y1/Y4/Y5/Y7 varridas", {0xFE,0xFD,0xEF,0xDF,0x7F} <= sim.latches_seen,
          str(sorted(hex(x) for x in sim.latches_seen)))
    mem = sim.m.memory
    check("modo de jogo 0x0100 inicializado",
          mem[0x103]==0xFF and mem[0x104]==0x01 and mem[0x106]==0x00 and
          mem[0x11B]==0xFF and mem[0x120]==0xC9 and mem[0x125]==0xFF and
          mem[0x130]==0xC9 and mem[0x163]==0x00 and mem[0x164]==0x80)
    check("vetor IM1 = IRQ propria", mem[0x38]==0xC3 and
          (mem[0x39]|(mem[0x3A]<<8)) != 0x003B, hex(mem[0x39]|(mem[0x3A]<<8)))
    check("titulo desenhado (4 cores)", min(sim.colors())>200, str(sim.colors()))
    save_images(sim, "/tmp/color-baseball-title.ppm", "preview-title.png")
    print("preview-title.png atualizado")
def joystick_start_check(extra_name, extra_ok):
    sim = Sim(); sim.run(2); sim.press(1,0x20); sim.run(0.5)
    check("fogo comeca modo joystick", sim.var("_control_joystick_mode")==1)
    check(extra_name, extra_ok(sim))
    check("nao travou", not sim.m.halted)
    return sim

sim = Sim(); sim.run(2); common_title(sim)
sim.press(5,0x02); sim.run(0.5)
check("M comeca: entrada1 alta voce arremessa",
      sim.var("_control_joystick_mode")==0 and sim.var("_inning")==1 and
      sim.var("_half_inning")==0 and sim.var("_game_state")==0 and
      sim.var("_outs")==0)
save_images(sim, PPM); print("preview.png atualizado")
# arremessar com fogo; lance resolve (strike/bola/foul/hit/out)
sim.press(5,0x02,0.15); sim.run(0.3)
check("fogo arremessa", sim.var("_game_state")==1 or sim.var("_last_result")!=0,
      "estado=%d"%sim.var("_game_state"))
sim.run(4)
check("lance resolve e volta a espera/pausa",
      sim.var("_game_state") in (0,2,3) and
      (sim.var("_strikes")+sim.var("_balls_count")+sim.var("_outs")>0 or
       sim.var("_last_result")!=0),
      "estado=%d resultado=%d s=%d b=%d outs=%d"%(sim.var("_game_state"),
      sim.var("_last_result"),sim.var("_strikes"),sim.var("_balls_count"),sim.var("_outs")))
# bola rapida p baixo
sim2=start_keyboard()
sim2.pressed[1]=0x01; sim2.press(5,0x02,0.15); sim2.pressed[1]=0
check("baixo+fogo = bola rapida", sim2.var("_pitch_type")==1,
      "tipo=%d"%sim2.var("_pitch_type"))
# forcar 3 outs na alta -> baixa (voce rebate), CPU arremessa sozinha
sim3=start_keyboard()
sim3.poke("_outs",2); sim3.poke("_strikes",2)
sim3.press(5,0x02,0.15)  # arremessa; pode nao ser out...
for i in range(14):
    sim3.run(1)
    if sim3.var("_half_inning")==1: break
    if sim3.var("_game_state")==0:
        sim3.poke("_outs",2); sim3.poke("_strikes",2)
        sim3.press(5,0x02,0.15)
check("3 outs viram p baixa", sim3.var("_half_inning")==1,
      "metade=%d outs=%d"%(sim3.var("_half_inning"),sim3.var("_outs")))
# na baixa, CPU arremessa e swing no tempo pode rebater
swung=False
for i in range(60):
    sim3.run(0.12)
    if sim3.var("_game_state")==1 and sim3.var("_pitch_y")>=146:
        sim3.press(5,0x02,0.1); swung=True; break
check("CPU arremessa na baixa e swing sai", swung,
      "estado=%d pitch_y=%d swings=%d"%(sim3.var("_game_state"),
      sim3.var("_pitch_y"),sim3.var("_swings")))
sim3.run(3)
check("rebatida/lance da baixa resolve", sim3.var("_last_result")!=0 or
      sim3.var("_game_state") in (0,2,3),
      "resultado=%d estado=%d"%(sim3.var("_last_result"),sim3.var("_game_state")))
# fim: entrada3 baixa 3 outs com placar diferente
sim4=start_keyboard()
sim4.poke("_inning",3); sim4.poke("_half_inning",1)
sim4.poke("_score",3); sim4.poke("_score_cpu",1)
sim4.poke("_outs",3); sim4.poke("_game_state",2); sim4.poke("_state_timer",1)
sim4.run(3)
check("fim da 3a entrada encerra partida", sim4.var("_game_state")==4,
      "estado=%d entrada=%d"%(sim4.var("_game_state"),sim4.var("_inning")))
sim4.press(5,0x02,0.2); sim4.run(0.5)
check("M no fim volta titulo", sim4.var("_inning")==1)
simj=joystick_start_check("joystick entrada1", lambda s: s.var("_inning")==1)
simj.press(1,0x20,0.15); simj.run(0.3)
check("fogo joystick arremessa", simj.var("_game_state")==1 or
      simj.var("_last_result")!=0)
ok=all(checks)
print("SMOKE TEST:", "OK" if ok else "FALHOU", "(%d/%d verificacoes)"%(sum(checks),len(checks)))
sys.exit(0 if ok else 1)
