#!/usr/bin/env python3
# Writes src/presets.h: the kits (8 sounds each, in human units here) and the preset beats.
# Every kit keeps the same track roles so every beat plays on every kit:
#   1 KICK  2 SNARE  3 CLAP  4 CLOSED HAT  5 OPEN HAT  6 TOM / LOW  7 PERC  8 FX
import math, os

NP = 128
P = dict(TABLE=0, POS=1, SCAN=2, STIME=3, FM=4, WAVE=5, WOCT=6, WDEC=7, TUNE=8, DROP=9, PTIME=10, SHAPE=11, BODY=12,
         DECAY=13, CLICK=14, DRIVE=15, NOISE=16, NDEC=17, COLOR=18, RES=19, NMODE=20, BURST=21, FILTER=22, CRUSH=23,
         LEVEL=24, PAN=25, SEND=26, CHOKE=27, VEL=28, LEN=29, RATE=30, XY=31,
         SYR=32, SKIT=33, SSND=34, PENV=35, PDEC=36, SDEC=37, STONE=38, SDRV=39,
         BASS=40, BWAVE=41, BCUT=42, BRES=43, BENV=44, BDEC=45, BACC=46, GLIDE=47,
         DIR=48, RNDSTP=49, TSWING=50, DICE=51, GATE=52,
         O2=64, O2TAB=65, O2POS=66, O2SEMI=67, O2FINE=68, O2SCAN=69, O2STIME=70, O2SMODE=71,
         O1SMODE=72, O2DEC=73, O2FM=74, NTYPE=75, TICK=76, TTONE=77, TDEC=78, TTYPE=79,
         FTYPE=80, FCUT=81, FRES=82, FGAIN=83, FENV=84, FATK=85, FDEC=86, FKEY=87, MDEST=88, MAMT=89, MATK=90, MDEC=91, MLOOP=92,
         DRIFT=53, STRUCT=96, LEGATO=97, SGLIDE=98, M1=104, AATK=112, ADEC=113, AREL=114, ACURV=115, ACLIP=116,
         V1D=120, V1A=121, V2D=122, V2A=123, P1D=124, P1A=125, P2D=126, P2A=127)
STRUCTS = ["OFF", "PUNCH KICK", "808 SUB", "WT STAB", "POLY CHORD", "FM HAT", "FM SNARE", "FM COWBELL", "FM ZAP", "FM CHIME", "FM TOM",
           "RING RIDE", "IND HIT", "RING RIM", "XMOD TOM", "XMOD PERC", "CLAP BURST", "WIRE SNARE", "SHAKER", "TICK RIM", "NOISE RISER", "WT PLUCK", "EXT GATE",
           "KICK 808", "KICK FM", "KICK SUB", "SNARE RES", "CLAP ROOM", "CYMBAL 6", "MEMBRANE", "STRING"]
NTAB = 68
MDESTS = ["PITCH", "O1 POS", "O2 POS", "O2 PITCH", "FM", "CUTOFF", "N.COLOR", "O2 LVL", "NOISE", "WAVE", "F.RES", "SCAN 1", "SCAN 2", "TICK", "DRIVE", "LEVEL", "PAN", "BODY"] + ["MACRO %d" % k for k in range(1, 9)]
SKITS = ["808", "909", "LOFI", "CHIP", "PERC", "WAVE"]
ROLE_SND = [0, 1, 4, 2, 3, 6, 8, 9]
TABLES = ["BASIC", "METAL", "FORMANT", "HARMONIC", "FOLD", "PULSE", "BITS", "GRIT"]
lg = math.log2
cl = lambda v: max(0.0, min(1.0, v))

def voice(name, table="BASIC", pos=0.0, scan=0.0, sweep=0.03, fm=0.0, wave=0.0, oct=0, wdec=1.0,
          note=40, drop=0, fall=0.03, shape=0.0, body=0.0, decay=0.2, click=0.0, drive=0.0,
          noise=0.0, ndec=0.1, color=4000, res=0.2, mode="HP", burst=0, filt=None, crush=0.0,
          level=0.75, pan=0.0, send=0.3, choke=0, vel=0.6, xy=0.4,
          drum=0.0, skit="808", snd=None, penv=0, pdec=0.04, sdec=1.0, stone=0.0, sdrv=0.0,
          bass=0.0, bwave="SQUELCH", cut=0.45, bres=0.55, env=0.45, bdec=0.18, acc=0.5, glide=0.35, ex=None,
          st="OFF", mac=None, adec=None, adecp=None, aatk=0.0, arel=0.0, curve=0.0, clip=0.0, legato=0, sglide=0.0, vmod=None, pmod=None, bus=0):
    p = [0.0] * NP
    p[P["TABLE"]] = ALLTABLES.index(table) / (NTAB - 1)
    p[P["POS"]] = pos; p[P["SCAN"]] = cl(0.5 + scan / 2); p[P["STIME"]] = cl(lg(sweep / 0.004) / 8)
    p[P["FM"]] = fm; p[P["WAVE"]] = wave; p[P["WOCT"]] = (oct + 2) / 4; p[P["WDEC"]] = cl(lg(wdec / 0.05) / 5.32)
    p[P["TUNE"]] = cl((note - 24) / 72); p[P["DROP"]] = cl(drop / 48); p[P["PTIME"]] = cl(lg(fall / 0.004) / 6.6)
    p[P["SHAPE"]] = shape; p[P["BODY"]] = body; p[P["DECAY"]] = cl(lg(decay / 0.015) / 7.4)
    p[P["CLICK"]] = click; p[P["DRIVE"]] = drive
    p[P["NOISE"]] = noise; p[P["NDEC"]] = cl(lg(ndec / 0.008) / 7.5); p[P["COLOR"]] = cl(lg(color / 60) / 8)
    p[P["RES"]] = res; p[P["NMODE"]] = ["LP", "BP", "HP", "GB", "GB7", "MTL", "BELL"].index(mode) / 6; p[P["BURST"]] = burst / 4
    p[P["FILTER"]] = 1.0 if filt is None else cl(lg(filt / 60) / 8); p[P["CRUSH"]] = crush
    if mode.startswith("GB"): p[P["COLOR"]] = cl(lg(color / 2 / 60) / 8)   # GB: color = the register clock
    p[P["LEVEL"]] = level; p[P["PAN"]] = cl(0.5 + pan / 2); p[P["SEND"]] = send; p[P["CHOKE"]] = choke / 3
    p[P["VEL"]] = vel; p[P["LEN"]] = 15 / 127; p[P["RATE"]] = 7 / 11; p[P["XY"]] = xy   # 16 steps of 1/16
    p[P["DICE"]] = 1.0
    # Phase 1 defaults: OSC 2 off, filter OFF, mod envelope at 0
    for k, v in dict(O2SEMI=0.5, O2FINE=0.5, O2SCAN=0.5, O2STIME=0.5, O2DEC=0.5, TTONE=0.6, TDEC=0.4, FCUT=0.8, FRES=0.2, FGAIN=0.5, FENV=0.5, FDEC=0.4, MAMT=0.5, MDEC=0.4).items(): p[P[k]] = v
    # MOLA: the Sound Structure (macros raw 0..1; adec in seconds), AMP, velocity / pressure mods
    for k in range(8): p[P["M1"] + k] = 0.5
    p[P["ADEC"]] = 0.5; p[P["V1A"]] = p[P["V2A"]] = p[P["P1A"]] = p[P["P2A"]] = 0.5
    p[P["STRUCT"]] = STRUCTS.index(st) / (len(STRUCTS) - 1)
    if mac: 
        for k, v in enumerate(mac): p[P["M1"] + k] = v
    if adec is not None: p[P["ADEC"]] = cl(lg(adec / 0.005) / 10)
    if adecp is not None: p[P["ADEC"]] = adecp   # raw: with a decay macro, 0.5 = as the macro says
    p[56] = bus / 2   # BUS (P_SEQ8)
    p[P["AATK"]] = aatk; p[P["AREL"]] = arel; p[P["ACURV"]] = curve; p[P["ACLIP"]] = clip; p[P["LEGATO"]] = legato; p[P["SGLIDE"]] = sglide
    TGT = ["OFF"] + MDESTS
    for (d, a), (kd, ka) in zip((vmod or []), (("V1D", "V1A"), ("V2D", "V2A"))): p[P[kd]] = TGT.index(d) / 65; p[P[ka]] = cl(0.5 + a / 2)
    for (d, a), (kd, ka) in zip((pmod or []), (("P1D", "P1A"), ("P2D", "P2A"))): p[P[kd]] = TGT.index(d) / 65; p[P[ka]] = cl(0.5 + a / 2)
    for k, v in (ex or {}).items():   # Phase 1 knobs, raw 0..1 (tables / modes by name)
        if k in ("O2TAB",): v = ALLTABLES.index(v) / (NTAB - 1)
        elif k in ("O2SMODE", "O1SMODE"): v = SMODES.index(v) / 15
        elif k == "FTYPE": v = ["OFF", "LPF", "HPF", "BPF", "LSF", "HSF", "PEQ", "NOTCH"].index(v) / 7
        elif k == "NTYPE": v = ["WHITE", "PINK", "BROWN", "PURPLE", "RES"].index(v) / 4
        elif k == "TTYPE": v = ["SINE", "PULSE", "H.SAW", "BURST", "CLICK"].index(v) / 4
        elif k == "MDEST": v = MDESTS.index(v) / (len(MDESTS) - 1)
        elif k == "O2SEMI": v = (v + 24) / 48
        p[P[k]] = v
    # DRUM: Syrup's drum engine (snd None = the track role's drum, filled in below)
    p[P["SYR"]] = drum; p[P["SKIT"]] = SKITS.index(skit) / 5; p[P["SSND"]] = -1 if snd is None else snd / 9
    p[P["PENV"]] = cl(0.5 + penv / 72); p[P["PDEC"]] = cl(lg(pdec / 0.002) / 8); p[P["SDEC"]] = cl(0.5 + lg(sdec) / 4)
    p[P["STONE"]] = cl(0.5 + stone / 2); p[P["SDRV"]] = sdrv
    # 303: Syrup's SQUELCH / a 303 (bdec: the filter sweep's decay, seconds)
    p[P["BASS"]] = bass; p[P["BWAVE"]] = ["SQUELCH", "SAW", "SQUARE"].index(bwave) / 2; p[P["BCUT"]] = cut; p[P["BRES"]] = bres
    p[P["BENV"]] = env; p[P["BDEC"]] = cl(lg(bdec / 0.03) / 6); p[P["BACC"]] = acc; p[P["GLIDE"]] = glide
    return (name[:5], p)

SMODES = ["SWEEP", "FWD", "REV", "SAW", "RAMP", "TRI", "SINE", "RANDOM", "SMOOTH", "STEP 2", "STEP 3", "STEP 4", "STEP 8", "BOUNCE", "EXP", "LOG"]
ALLTABLES = ["BASIC", "METAL", "FORMANT", "HARMONIC", "FOLD", "PULSE", "BITS", "GRIT",
 "CR SINE", "CR SAW", "CR TRI", "CR SQUARE", "CR ORGAN", "CR VOX", "CR FM", "CR RATE", "FD SINE", "FD TRI", "FD SAW", "FD DUAL", "FD ASYM", "FD HARM", "FD PULSE", "FD WRAP",
 "SH TANH", "SH HARD", "SH CHEBY2", "SH CHEBY3", "SH CHEBY5", "SH SIGN", "SH RECT", "SH CUBIC", "DT PULSE", "DT SAWPW", "DT DOUBLE", "DT TRIPLE", "DT STAIR", "DT GATE", "DT PWM", "DT SKEW",
 "MO SIN-SAW", "MO SAW-SQR", "MO SQR-TRI", "MO TRI-SIN", "MO SIN-SQR", "MO VOWEL", "MO BELL", "MO SYNC", "FX SINSIN", "FX SIN3", "FX ODD", "FX EVEN", "FX FM2", "FX FM3", "FX RING", "FX PHASE",
 "GL STEPS", "GL HOLD", "GL MASK", "GL XOR", "GL SHUF", "GL DROP", "GL NOISE", "GL CHIRP", "USER 1", "USER 2", "USER 3", "USER 4"]
def B303(name="303", **kw):   # the 303 layer alone, tuned to C2 (a step's NOTE 60 = C2)
    kw.setdefault("level", 0.8); kw.setdefault("send", 0.15); kw.setdefault("vel", 0.9)
    return V(name, note=36, bass=0.9, **kw)

def S(name, kit, snd, level=0.8, **kw):   # a Syrup drum, alone: only the DRUM layer sounds
    return V(name, note=60, drum=1.0, skit=kit, snd=snd, level=level, **kw)

V = voice
KITS = [
 ("808", [   # the TR-808's circuits: bridged-T kick and toms, two-skin snare, six-square metal, two-square cowbell
   V("KICK", note=33.2, drop=3, fall=0.02, body=1.0, decay=0.9, click=0.12, send=0.04, level=0.9),
   V("SNARE", table="BASIC", pos=0.0, wave=0.55, oct=1, wdec=0.6, note=58.4, drop=1.5, fall=0.008, body=0.75, decay=0.14, noise=0.7, ndec=0.18, color=2000, mode="HP", send=0.3, level=0.78),
   V("CLAP", noise=1.0, ndec=0.2, color=1000, res=0.45, mode="BP", burst=3, send=0.45, level=0.8),
   V("CHAT", noise=1.0, ndec=0.05, note=69, color=7000, res=0.2, mode="MTL", choke=1, pan=0.15, send=0.15, level=0.8),
   V("OHAT", noise=1.0, ndec=0.45, note=69, color=6800, res=0.2, mode="MTL", choke=1, pan=-0.15, send=0.3, level=0.68),
   V("TOM", note=42, drop=2, fall=0.05, body=1.0, decay=0.35, noise=0.12, ndec=0.1, color=600, mode="LP", pan=-0.3, send=0.3, level=0.8),
   V("COWBL", noise=0.9, ndec=0.28, note=69, color=2640, res=0.4, mode="BELL", pan=0.25, send=0.3, level=0.6),
   V("CLAVE", table="BASIC", pos=0.0, wave=0.9, oct=1, wdec=1.0, note=87, decay=0.03, pan=0.3, send=0.4, level=0.55)]),
 ("909", [   # the TR-909: swept kick with its noise click, two-oscillator snare, 6-bit sampled hats and ride
   V("KICK", note=33, drop=26, fall=0.045, shape=0.15, body=1.0, decay=0.45, click=0.55, drive=0.45, send=0.04, level=0.88),
   V("SNARE", table="BASIC", pos=0.33, wave=0.5, oct=1, wdec=0.7, note=54.6, drop=4, fall=0.015, shape=0.3, body=0.6, decay=0.15, noise=0.95, ndec=0.22, color=2500, res=0.1, mode="HP", drive=0.25, send=0.32, level=0.8),
   V("CLAP", noise=1.0, ndec=0.32, color=1200, res=0.5, mode="BP", burst=3, send=0.5, level=0.8),
   V("CHAT", noise=0.95, ndec=0.06, note=74, color=8500, res=0.15, mode="MTL", crush=0.5, choke=1, pan=0.15, send=0.15, level=0.6),
   V("OHAT", noise=0.9, ndec=0.5, note=74, color=8000, res=0.15, mode="MTL", crush=0.5, choke=1, pan=-0.15, send=0.3, level=0.55),
   V("TOM", note=43, drop=5, fall=0.05, body=0.95, decay=0.4, noise=0.2, ndec=0.08, color=800, mode="LP", pan=-0.3, send=0.32, level=0.8),
   V("RIM", table="BASIC", pos=0.0, wave=0.5, oct=2, wdec=0.5, note=71, shape=0.5, body=0.8, decay=0.03, click=0.6, pan=0.3, send=0.4, level=0.6),
   V("RIDE", noise=0.8, ndec=1.3, note=64, color=5000, res=0.3, mode="MTL", crush=0.5, pan=0.3, send=0.35, level=0.6)]),
 ("606", [   # the TR-606: short punchy kick, noisy snare, thin six-square metal hats and cymbal, two toms
   V("KICK", note=34.5, drop=6, fall=0.015, body=1.0, decay=0.28, click=0.3, drive=0.15, send=0.04, level=0.88),
   V("SNARE", table="BASIC", pos=0.0, wave=0.3, oct=1, wdec=0.5, note=59, drop=2, fall=0.01, body=0.55, decay=0.1, noise=0.95, ndec=0.16, color=3200, mode="HP", send=0.3, level=0.78),
   V("SNAP", note=62, drop=2, fall=0.008, body=0.4, decay=0.05, noise=1.0, ndec=0.08, color=4200, res=0.25, mode="HP", click=0.3, send=0.35, level=0.7),
   V("CHAT", noise=1.0, ndec=0.04, note=72, color=9000, res=0.15, mode="MTL", choke=1, pan=0.15, send=0.15, level=0.85),
   V("OHAT", noise=1.0, ndec=0.3, note=72, color=8800, res=0.15, mode="MTL", choke=1, pan=-0.15, send=0.3, level=0.72),
   V("L.TOM", note=49, drop=2, fall=0.03, body=1.0, decay=0.22, noise=0.08, ndec=0.05, color=900, mode="LP", pan=-0.3, send=0.3, level=0.78),
   V("H.TOM", note=56, drop=2, fall=0.03, body=1.0, decay=0.18, noise=0.08, ndec=0.05, color=1200, mode="LP", pan=0.3, send=0.3, level=0.74),
   V("CYMB", noise=1.0, ndec=1.0, note=66, color=6000, res=0.35, mode="MTL", pan=0.2, send=0.4, level=0.62)]),
 ("CHIP", [   # Syrup's chip kit recipe: Game Boy noise register, hard squares, 4-bit stepped volume (CRUSH on)
   V("KICK", note=29.5, drop=37.8, fall=0.2, shape=1.0, body=0.9, decay=0.9, crush=0.05, send=0.05, level=0.78),
   V("SNARE", note=57, shape=1.0, body=0.45, decay=0.07, noise=0.95, ndec=0.45, color=9000, mode="GB", crush=0.05, send=0.3, level=0.72),
   V("CLAP", noise=1.0, ndec=0.25, color=12000, mode="GB", burst=3, crush=0.05, send=0.4, level=0.7),
   V("CHAT", noise=0.8, ndec=0.06, color=30000, mode="GB7", crush=0.05, choke=1, pan=0.2, send=0.15, level=0.55),
   V("OHAT", noise=0.75, ndec=0.7, color=30000, mode="GB7", crush=0.05, choke=1, pan=-0.2, send=0.25, level=0.48),
   V("TOM", note=45, drop=14, fall=0.15, shape=1.0, body=0.85, decay=0.35, crush=0.05, pan=-0.25, send=0.3, level=0.7),
   V("BLIP", table="PULSE", pos=0.5, wave=0.8, oct=1, note=79, drop=-12, fall=0.02, decay=0.1, crush=0.05, pan=0.3, send=0.45, level=0.5),
   V("ZAP", table="PULSE", pos=0.0, wave=0.8, note=84, drop=36, fall=0.15, decay=0.3, crush=0.05, send=0.5, level=0.55)]),
 ("DUST", [
   V("KICK", note=31, drop=20, fall=0.04, body=0.95, decay=0.38, click=0.3, drive=0.5, filt=1800, crush=0.25, send=0.08, level=0.88),
   V("SNARE", table="GRIT", pos=0.3, wave=0.3, note=48, drop=6, shape=0.3, body=0.5, decay=0.15, noise=0.9, ndec=0.22, color=2200, res=0.3, mode="BP", filt=6000, crush=0.3, drive=0.3, send=0.4),
   V("SNAP", noise=1.0, ndec=0.07, color=2600, res=0.5, mode="BP", burst=1, filt=7000, crush=0.25, send=0.45, level=0.7),
   V("CHAT", noise=0.8, ndec=0.035, color=7000, mode="HP", filt=9000, crush=0.35, choke=1, pan=0.2, send=0.2, level=0.55),
   V("SHAKR", noise=0.9, ndec=0.09, color=6000, res=0.3, mode="BP", crush=0.3, pan=-0.2, send=0.25, level=0.45),
   V("TOM", note=41, drop=8, fall=0.06, body=0.9, decay=0.4, filt=2500, crush=0.3, pan=-0.3, send=0.4),
   V("RIM", note=70, shape=0.7, body=0.7, decay=0.035, click=0.6, noise=0.2, ndec=0.01, color=2500, mode="BP", crush=0.3, pan=0.3, send=0.45, level=0.55),
   V("VINYL", table="GRIT", pos=1.0, wave=0.45, note=30, decay=1.6, noise=0.85, ndec=1.3, color=900, res=0.6, mode="BP", crush=0.5, filt=4000, send=0.2, level=0.6)]),
 ("TRAP", [
   V("808", note=31, drop=14, fall=0.06, body=1.0, decay=2.0, click=0.2, drive=0.55, wave=0.2, send=0.05, level=0.85, xy=0.6),
   V("SNARE", table="FOLD", pos=0.4, wave=0.3, note=55, drop=8, fall=0.015, shape=0.3, body=0.45, decay=0.12, noise=0.95, ndec=0.18, color=4500, mode="HP", res=0.15, send=0.35),
   V("CLAP", noise=1.0, ndec=0.35, color=1400, res=0.5, mode="BP", burst=2, drive=0.3, send=0.55, level=0.82),
   V("CHAT", noise=1.0, ndec=0.035, note=69, color=7500, res=0.2, mode="MTL", choke=1, pan=0.1, send=0.15, level=0.8),
   V("OHAT", noise=1.0, ndec=0.32, note=69, color=7200, res=0.2, mode="MTL", choke=1, pan=-0.1, send=0.3, level=0.68),
   V("KICK2", note=36, drop=24, fall=0.02, body=0.9, decay=0.25, click=0.7, drive=0.5, send=0.05, level=0.8),
   V("PERC", table="HARMONIC", pos=0.5, wave=0.8, oct=1, note=67, drop=5, fall=0.01, decay=0.1, pan=0.35, send=0.45, level=0.5),
   V("LASER", table="FORMANT", pos=0.2, scan=0.8, sweep=0.2, wave=0.8, note=88, drop=40, fall=0.25, decay=0.4, fm=0.3, send=0.6, level=0.5)]),
 ("WAVES", [
   V("KICK", table="FORMANT", pos=0.0, scan=0.9, sweep=0.04, wave=0.6, fm=0.2, note=30, drop=28, fall=0.04, body=0.8, decay=0.5, click=0.2, drive=0.3, send=0.06, level=0.86, xy=0.5),
   V("SNARE", table="FOLD", pos=0.5, scan=0.5, sweep=0.06, wave=0.7, fm=0.4, note=53, drop=10, fall=0.02, body=0.3, decay=0.18, noise=0.7, ndec=0.18, color=3800, res=0.3, mode="BP", send=0.4, xy=0.7),
   V("VOX", table="FORMANT", pos=0.7, scan=-0.6, sweep=0.12, wave=0.9, note=55, drop=3, decay=0.22, noise=0.3, ndec=0.05, color=2000, mode="BP", send=0.5, level=0.6, xy=0.8),
   V("CHAT", table="METAL", pos=0.9, scan=-0.5, sweep=0.02, wave=0.8, oct=2, wdec=0.6, note=62, decay=0.06, noise=0.45, ndec=0.04, color=8000, mode="HP", choke=1, pan=0.2, send=0.2, level=0.6, xy=0.7),
   V("OHAT", table="METAL", pos=1.0, scan=-0.8, sweep=0.3, wave=0.8, oct=2, note=62, decay=0.6, noise=0.4, ndec=0.45, color=8000, mode="HP", choke=1, pan=-0.2, send=0.4, level=0.52, xy=0.7),
   V("BELL", table="HARMONIC", pos=0.6, scan=0.4, sweep=0.2, wave=0.85, fm=0.35, note=67, decay=0.9, oct=0, pan=-0.35, send=0.55, level=0.5, xy=0.8),
   V("GRIT", table="GRIT", pos=0.5, scan=0.5, sweep=0.05, wave=0.8, fm=0.5, note=58, drop=12, fall=0.03, decay=0.12, crush=0.2, pan=0.35, send=0.4, level=0.55, xy=0.9),
   V("SWEEP", table="HARMONIC", pos=0.0, scan=1.0, sweep=0.5, wave=0.8, fm=0.25, note=48, drop=-12, fall=0.4, decay=0.7, noise=0.3, ndec=0.6, color=3000, res=0.7, mode="BP", send=0.7, level=0.45, xy=1.0)]),
 ("LATIN", [
   V("KICK", note=33, drop=16, fall=0.04, body=0.95, decay=0.35, click=0.2, send=0.08, level=0.82),
   V("RIM", note=74, shape=0.6, body=0.8, decay=0.04, click=0.5, noise=0.25, ndec=0.012, color=3200, mode="BP", send=0.4, level=0.62),
   V("CLAP", noise=1.0, ndec=0.2, color=1300, res=0.45, mode="BP", burst=3, send=0.5, level=0.72),
   V("SHAKR", noise=0.95, ndec=0.07, color=6500, res=0.3, mode="BP", pan=0.25, send=0.25, level=0.5),
   V("GUIRO", table="GRIT", pos=0.2, wave=0.4, note=70, noise=0.8, ndec=0.18, color=4000, res=0.6, mode="BP", burst=4, decay=0.15, pan=-0.25, send=0.35, level=0.48),
   V("CONGA", note=55, drop=5, fall=0.015, body=0.9, decay=0.28, click=0.2, wave=0.2, table="FORMANT", pos=0.3, pan=-0.35, send=0.3, level=0.68),
   V("BONGO", note=66, drop=5, fall=0.01, body=0.9, decay=0.15, click=0.25, pan=0.35, send=0.3, level=0.62),
   V("CLAVE", note=88, shape=0.2, body=0.9, decay=0.06, click=0.2, pan=0.15, send=0.45, level=0.5)]),
 ("ELECTRO", [
   V("KICK", note=28, drop=34, fall=0.07, body=1.0, decay=0.8, click=0.4, drive=0.35, send=0.05, level=0.88),
   V("SNARE", note=50, drop=10, fall=0.02, shape=0.15, body=0.5, decay=0.12, noise=0.9, ndec=0.16, color=2800, res=0.4, mode="BP", send=0.45),
   V("CLAP", noise=1.0, ndec=0.25, color=1100, res=0.55, mode="BP", burst=3, send=0.55, level=0.78),
   V("CHAT", noise=1.0, ndec=0.045, note=69, color=7000, res=0.2, mode="MTL", choke=1, pan=0.2, send=0.2, level=0.8),
   V("OHAT", noise=1.0, ndec=0.38, note=69, color=6800, res=0.2, mode="MTL", choke=1, pan=-0.2, send=0.35, level=0.68),
   V("TOM", note=40, drop=24, fall=0.12, body=0.95, decay=0.5, click=0.2, drive=0.2, pan=-0.3, send=0.4),
   V("COWBL", noise=0.9, ndec=0.25, note=69, color=2640, res=0.4, mode="BELL", pan=0.3, send=0.4, level=0.58),
   V("ZAP", table="BASIC", pos=0.9, scan=-0.9, sweep=0.06, wave=0.7, fm=0.6, note=84, drop=44, fall=0.08, body=0.3, decay=0.2, send=0.55, level=0.55)]),
 ("METAL", [
   V("KICK", table="FOLD", pos=0.2, scan=0.8, sweep=0.02, wave=0.5, fm=0.3, note=31, drop=30, fall=0.035, body=0.8, decay=0.45, click=0.5, drive=0.8, crush=0.15, send=0.08, level=0.82),
   V("SNARE", table="METAL", pos=0.3, scan=0.7, sweep=0.03, wave=0.6, fm=0.5, note=50, drop=12, fall=0.02, body=0.3, decay=0.2, noise=0.85, ndec=0.25, color=2500, res=0.5, mode="BP", drive=0.6, send=0.45),
   V("CLANG", table="METAL", pos=0.8, scan=-0.4, sweep=0.1, wave=0.9, fm=0.6, oct=0, note=58, decay=0.6, noise=0.3, ndec=0.1, color=4000, mode="HP", drive=0.4, pan=0.3, send=0.6, level=0.5),
   V("CHAT", table="GRIT", pos=0.9, wave=0.5, oct=2, note=60, decay=0.04, noise=0.8, ndec=0.03, color=7000, mode="HP", crush=0.4, choke=1, pan=0.2, send=0.2, level=0.58),
   V("OHAT", table="GRIT", pos=0.9, wave=0.5, oct=2, note=60, decay=0.4, noise=0.75, ndec=0.35, color=6500, mode="HP", crush=0.4, choke=1, pan=-0.2, send=0.35, level=0.5),
   V("TOM", table="FOLD", pos=0.5, wave=0.5, fm=0.4, note=42, drop=14, fall=0.05, body=0.8, decay=0.4, drive=0.5, pan=-0.3, send=0.4),
   V("ANVIL", table="HARMONIC", pos=0.9, wave=0.8, fm=0.7, note=72, drop=2, decay=0.5, drive=0.3, pan=-0.35, send=0.5, level=0.5),
   V("NOISE", table="GRIT", pos=1.0, scan=-1.0, sweep=0.2, wave=0.6, note=40, drop=-24, fall=0.3, decay=0.6, noise=0.8, ndec=0.5, color=1500, res=0.8, mode="BP", crush=0.5, drive=0.6, send=0.5, level=0.5)]),
]
# Syrup's drum engine (the DRUM layer), kit for kit: the same circuits as SYRUP's own drum machine, played live
def syrkit(kit, hats=(0.8, 0.68), extra=((6, "TOM"), (8, "BELL"), (9, "CRASH")), lv=(0.86, 0.78, 0.76), **kw):
    return [S("KICK", kit, 0, level=lv[0], send=0.05), S("SNARE", kit, 1, level=lv[1], send=0.3), S("CLAP", kit, 4, level=lv[2], send=0.45),
            S("CHAT", kit, 2, level=hats[0], choke=1, pan=0.15, send=0.15), S("OHAT", kit, 3, level=hats[1], choke=1, pan=-0.15, send=0.3),
            S(extra[0][1], kit, extra[0][0], level=0.76, pan=-0.3, send=0.3), S(extra[1][1], kit, extra[1][0], level=0.6, pan=0.25, send=0.35),
            S(extra[2][1], kit, extra[2][0], level=0.58, pan=0.2, send=0.4)]
KITS += [
 ("S.808", syrkit("808", extra=((6, "TOM"), (8, "COWBL"), (9, "CYMB")))),
 ("S.909", syrkit("909", extra=((6, "TOM"), (5, "RIM"), (9, "CRASH")))),
 ("S.LOFI", syrkit("LOFI", extra=((6, "TOM"), (5, "RIM"), (9, "CRASH")), lv=(0.9, 0.8, 0.76))),
 ("S.CHIP", syrkit("CHIP", hats=(1.0, 0.95), lv=(0.95, 0.95, 1.0), extra=((6, "TOM"), (7, "H.TOM"), (8, "BELL")))),
 ("S.PERC", [S("KICK", "808", 0, level=0.84, sdec=0.6, send=0.05), S("CNG.H", "PERC", 7, level=0.72, pan=0.2, send=0.3), S("CLAVE", "PERC", 5, level=0.6, pan=0.3, send=0.4),
             S("SHAKR", "PERC", 0, level=0.62, choke=1, pan=0.15, send=0.2), S("TAMB", "PERC", 3, level=0.56, choke=1, pan=-0.15, send=0.3),
             S("CNG.L", "PERC", 6, level=0.76, pan=-0.3, send=0.3), S("BONGO", "PERC", 8, level=0.66, pan=0.35, send=0.3), S("GUIRO", "PERC", 4, level=0.56, pan=-0.2, send=0.35)]),
 ("S.WAVE", [S("KICK", "WAVE", 0, level=0.86, send=0.05), S("SNARE", "WAVE", 1, table="FORMANT", pos=0.4, send=0.3), S("CLAP", "WAVE", 4, table="FORMANT", pos=0.4, send=0.45),
             S("CHAT", "WAVE", 2, table="METAL", pos=0.5, level=0.7, choke=1, pan=0.15, send=0.15), S("OHAT", "WAVE", 3, table="METAL", pos=0.5, level=0.6, choke=1, pan=-0.15, send=0.3),
             S("TOM", "WAVE", 6, table="FORMANT", pos=0.3, level=0.76, pan=-0.3, send=0.3), S("BELL", "WAVE", 8, table="HARMONIC", pos=0.6, level=0.6, pan=0.25, send=0.4),
             S("CRASH", "WAVE", 9, table="METAL", pos=0.7, level=0.55, pan=0.2, send=0.4)]),
]
KITS += [
 ("ACID", syrkit("909", extra=((6, "TOM"), (5, "RIM"), (9, "CRASH")))[:7] + [B303(bwave="SAW", cut=0.28, bres=0.78, env=0.55, bdec=0.25, acc=0.65)]),
 ("CYBER", [   # Phase 1: two oscillators, scan modes, coloured noise, the filter and its envelope, the mod envelope
   V("KICK", note=31, body=1.0, decay=0.55, click=0.2, drive=0.35, send=0.04, level=0.82,
     ex=dict(O2=0.55, O2TAB="FX FM2", O2POS=0.5, O2SEMI=12, O2DEC=0.25, O2SMODE="EXP", O2SCAN=0.0, O2STIME=0.35, MDEST="PITCH", MAMT=0.82, MDEC=0.32, TICK=0.5, TTONE=0.7, TDEC=0.3)),
   V("SNARE", body=0.6, note=52, decay=0.14, noise=1.0, ndec=0.25, color=3000, mode="HP", send=0.32, level=0.8,
     ex=dict(NTYPE="PINK", O2=0.5, O2TAB="FD DUAL", O2POS=0.3, O2SEMI=7, O2DEC=0.3, FTYPE="BPF", FCUT=0.62, FRES=0.35, FENV=0.75, FDEC=0.35, TICK=0.4)),
   V("CLAP", noise=1.0, ndec=0.3, color=1100, res=0.45, mode="BP", burst=3, send=0.5, level=0.8, ex=dict(NTYPE="RES", FTYPE="HPF", FCUT=0.42, FRES=0.3)),
   V("CHAT", choke=1, pan=0.15, send=0.15, level=0.66, note=70,
     ex=dict(O2=1.0, O2TAB="DT PWM", O2POS=0.4, O2SEMI=24, O2DEC=0.12, O2FM=0.7, O2SMODE="RANDOM", O2SCAN=1.0, O2STIME=0.15, FTYPE="HPF", FCUT=0.74, FRES=0.4)),
   V("OHAT", choke=1, pan=-0.15, send=0.3, level=0.58, note=70,
     ex=dict(O2=1.0, O2TAB="DT PWM", O2POS=0.4, O2SEMI=24, O2DEC=0.6, O2FM=0.7, O2SMODE="RANDOM", O2SCAN=1.0, O2STIME=0.15, FTYPE="HPF", FCUT=0.72, FRES=0.45, FENV=0.35, FDEC=0.5)),
   V("TOM", table="BASIC", wave=0.9, pos=0.0, wdec=0.4, note=43, drop=5, fall=0.06, decay=0.3, pan=-0.3, send=0.3, level=0.72,
     ex=dict(O1SMODE="BOUNCE", O2=0.4, O2TAB="SH CHEBY3", O2SEMI=-12, O2DEC=0.4, FTYPE="LPF", FCUT=0.55, FRES=0.6, FENV=0.85, FDEC=0.4)),
   V("GLTCH", table="GRIT", wave=0.0, note=60, decay=0.12, pan=0.3, send=0.4, level=0.62,
     ex=dict(O2=0.9, O2TAB="GL SHUF", O2POS=0.0, O2SCAN=1.0, O2SMODE="STEP 8", O2STIME=0.25, O2DEC=0.35, FTYPE="PEQ", FCUT=0.7, FGAIN=0.85, FRES=0.6, MDEST="O2 PITCH", MAMT=0.3, MDEC=0.4)),
   V("ZAP", note=72, body=0.8, decay=0.3, send=0.45, level=0.6, pan=-0.2,
     ex=dict(O2=0.7, O2TAB="MO SYNC", O2SMODE="SINE", O2SCAN=1.0, O2STIME=0.55, O2DEC=0.6, MDEST="PITCH", MAMT=0.15, MDEC=0.45, FTYPE="LPF", FCUT=0.4, FRES=0.75, FENV=1.0, FDEC=0.45))]),
 ("SQLCH", syrkit("808", extra=((6, "TOM"), (8, "COWBL"), (9, "CYMB")))[:7] + [B303("SQLCH")]),
 ("BOOM", [   # Sound Structures, built for weight: a punch kick, a wire snare, FM hats, an FM tom, a tick rim, an 808 that slides
   V("KICK", note=33, st="PUNCH KICK", mac=[0.22, 0.62, 0.3, 0.15, 0.5, 0.45, 0.35, 0.45], curve=0.35, clip=0.25, send=0.03, level=0.8, vel=0.5, vmod=[("MACRO 4", 0.5)]),
   V("SNARE", note=50, st="WIRE SNARE", mac=[0.45, 0.3, 0.75, 0.35, 0.55, 0.45, 0.3, 0.2], adec=0.3, clip=0.15, send=0.3, level=0.8, vmod=[("MACRO 3", 0.4)]),
   V("CLAP", note=48, st="CLAP BURST", mac=[0.5, 0.25, 0.55, 0.5, 0.45, 0.45, 0.1, 0.6], adec=0.8, send=0.45, level=0.8),
   V("CHAT", note=62, st="FM HAT", mac=[0.62, 0.7, 0.15, 0.75, 0.35, 0.1, 0.4, 0.6], choke=1, pan=0.15, send=0.12, level=0.6, vmod=[("CUTOFF", 0.3)]),
   V("OHAT", note=62, st="FM HAT", mac=[0.62, 0.7, 0.3, 0.72, 0.4, 0.55, 0.4, 0.6], choke=1, pan=-0.15, send=0.25, level=0.55),
   V("TOM", note=43, st="FM TOM", mac=[0.45, 0.5, 0.25, 0.3, 0.15, 0.4, 0.5, 0.2], pan=-0.25, send=0.3, level=0.72),
   V("PERC", note=60, st="TICK RIM", mac=[0.25, 0.2, 0.6, 0.65, 0.6, 0.4, 0.3, 0.38], pan=0.3, send=0.35, level=0.7, pmod=[("MACRO 4", 0.8)]),
   V("808", note=36, st="808 SUB", mac=[0.65, 0.3, 0.35, 0.15, 0.2, 0.4, 0.55, 0.25], curve=0.5, clip=0.3, send=0.05, level=0.75, vel=0.4, pmod=[("MACRO 7", 0.6)])]),
 ("XMOD", [   # FM and ring: an 808 kick, an FM snare, a room clap, a ring ride, a chime, a cowbell, a plucked string, a zap
   V("KICK", note=33, st="KICK 808", mac=[0.28, 0.42, 0.45, 0.35, 0.0, 0.25, 0.45, 0.04], adecp=0.72, send=0.05, level=0.8),
   V("SNARE", note=55, st="FM SNARE", mac=[0.45, 0.65, 0.1, 0.65, 0.65, 0.3, 0.55, 0.5], adec=0.3, send=0.35, level=0.78),
   V("CLAP", note=48, st="CLAP ROOM", mac=[0.57, 0.4, 0.5, 0.5, 0.3, 0.45, 0.45, 0.0], adec=0.6, send=0.4, level=0.78),
   V("RIDE", note=60, st="RING RIDE", mac=[0.75, 0.68, 0.7, 0.45, 0.3, 0.5, 0.25, 0.5], choke=1, pan=0.2, send=0.2, level=0.5),
   V("CHIME", note=64, st="FM CHIME", mac=[0.55, 0.71, 0.55, 0.6, 0.15, 0.35, 0.65, 0.65], pan=-0.2, send=0.4, level=0.55),
   V("COWBL", note=60, st="FM COWBELL", mac=[0.55, 0.33, 0.8, 0.6, 0.55, 0.35, 0.25, 0.3], pan=0.3, send=0.3, level=0.55),
   V("STRNG", note=48, st="STRING", mac=[0.75, 0.4, 0.3, 0.3, 0.6, 0.3, 0.1, 0.0], adecp=0.8, pan=-0.3, send=0.4, level=0.7),
   V("ZAP", note=40, st="FM ZAP", mac=[0.7, 0.85, 0.0, 0.5, 0.4, 0.35, 0.25, 0.2], send=0.5, level=0.6)]),
 ("IND", [   # industrial: a sub kick, a resonant snare, an industrial hit, a shaker, a ring rim, a cross-mod tom and perc, chords on 8
   V("KICK", note=31, st="KICK SUB", mac=[0.9, 0.3, 0.3, 0.6, 0.25, 0.5, 0.3, 0.2], adecp=0.62, send=0.04, level=0.82),
   V("SNARE", note=52, st="SNARE RES", mac=[0.4, 0.6, 0.7, 0.5, 0.4, 0.65, 0.3, 0.2], adecp=0.5, send=0.35, level=0.75),
   V("HIT", note=50, st="IND HIT", mac=[0.65, 0.6, 0.8, 0.65, 0.5, 0.6, 0.4, 0.5], send=0.4, level=0.62),
   V("SHAKR", note=60, st="SHAKER", mac=[0.15, 0.75, 0.7, 0.6, 0.25, 0.5, 0.6, 0.75], choke=1, send=0.15, level=0.6),
   V("RIM", note=60, st="RING RIM", mac=[0.65, 0.55, 0.7, 0.75, 0.35, 0.3, 0.6, 0.35], pan=0.25, send=0.3, level=0.6),
   V("TOM", note=41, st="XMOD TOM", mac=[0.35, 0.45, 0.5, 0.2, 0.6, 0.35, 0.45, 0.3], pan=-0.25, send=0.3, level=0.72),
   V("PERC", note=55, st="XMOD PERC", mac=[0.55, 0.5, 0.2, 0.4, 0.65, 0.4, 0.25, 0.4], pan=0.3, send=0.35, level=0.62),
   V("CHORD", note=48, st="POLY CHORD", mac=[0.45, 0.35, 0.6, 0.15, 0.05, 0.4, 0.25, 0.5], adecp=0.72, send=0.35, level=0.55, bus=2)]),
 ("DUB", [   # dub techno: deep sub kick with pulse tick, resonant snare, roomy clap, 6-square hats, dub membrane, echo pluck, Min7 chord
   V("KICK", note=31, st="PUNCH KICK", mac=[0.30, 0.55, 0.20, 0.10, 0.48, 0.40, 0.15, 0.55], curve=0.4, clip=0.2, send=0.04, level=0.82,
     ex=dict(TICK=0.35, TTYPE="PULSE", TTONE=0.35, TDEC=0.25)),
   V("SNARE", note=50, st="SNARE RES", mac=[0.42, 0.50, 0.62, 0.45, 0.35, 0.55, 0.25, 0.15], adecp=0.48, send=0.55, level=0.72),
   V("CLAP", note=48, st="CLAP ROOM", mac=[0.55, 0.45, 0.55, 0.48, 0.35, 0.55, 0.65, 0.05], adec=0.65, send=0.65, level=0.74),
   V("CHAT", note=62, st="CYMBAL 6", mac=[0.65, 0.55, 0.72, 0.35, 0.12, 0.45, 0.25, 0.15], adec=0.07, choke=1, pan=0.18, send=0.25, level=0.72),
   V("OHAT", note=62, st="CYMBAL 6", mac=[0.65, 0.55, 0.70, 0.40, 0.45, 0.45, 0.30, 0.20], adec=0.35, choke=1, pan=-0.18, send=0.45, level=0.65),
   V("TOM", note=40, st="MEMBRANE", mac=[0.38, 0.52, 0.40, 0.35, 0.50, 0.20, 0.45, 0.25], adecp=0.55, pan=-0.28, send=0.55, level=0.72),
   V("PLUCK", note=57, table="MO VOWEL", st="WT PLUCK", mac=[0.32, 0.35, 0.55, 0.28, 0.55, 0.60, 0.55, 0.35], adecp=0.55, pan=0.30, send=0.65, level=0.62, pmod=[("MACRO 5", 0.7)]),
   V("CHORD", note=45, table="MO SIN-SAW", st="POLY CHORD", mac=[0.42, 0.45, 0.42, 0.35, 0.04, 0.55, 0.30, 0.65], adecp=0.62, send=0.72, level=0.55, vmod=[("MACRO 3", 0.55)], pmod=[("MACRO 3", 0.8)])]),
 ("IDM", [   # braindance / micro-perc: FM kick with HF click tick, FM snare, tick rim, granular pluck, Karplus string, FM zap
   V("KICK", note=32, st="KICK FM", mac=[0.38, 0.28, 0.42, 0.22, 0.22, 0.15, 0.30, 0.22], adecp=0.52, send=0.05, level=0.80,
     ex=dict(TICK=0.45, TTYPE="CLICK", TTONE=0.75, TDEC=0.18)),
   V("SNARE", note=57, st="FM SNARE", mac=[0.52, 0.72, 0.08, 0.55, 0.72, 0.22, 0.68, 0.60], adec=0.22, send=0.35, level=0.74, vmod=[("MACRO 2", 0.5)]),
   V("RIM", note=64, st="TICK RIM", mac=[0.85, 0.18, 0.72, 0.78, 0.65, 0.35, 0.45, 0.22], pan=0.22, send=0.40, level=0.85),
   V("SHAKR", note=64, st="SHAKER", mac=[0.12, 0.80, 0.72, 0.75, 0.35, 0.55, 0.45, 0.72], choke=1, pan=0.15, send=0.20, level=0.60),
   V("OHAT", note=66, st="FM HAT", mac=[0.78, 0.82, 0.22, 0.80, 0.30, 0.40, 0.65, 0.70], choke=1, pan=-0.20, send=0.35, level=0.52),
   V("PLUCK", note=45, table="GL SHUF", st="WT PLUCK", mac=[0.28, 0.40, 0.65, 0.22, 0.68, 0.65, 0.50, 0.30], adecp=0.50, pan=-0.25, send=0.45, level=0.68, vmod=[("MACRO 2", 0.6)]),
   V("STRNG", note=55, st="STRING", mac=[0.65, 0.35, 0.45, 0.35, 0.72, 0.40, 0.15, 0.10], adecp=0.62, pan=0.32, send=0.45, level=0.68, pmod=[("MACRO 2", -0.5)]),
   V("ZAP", note=48, table="FX FM3", st="FM ZAP", mac=[0.75, 0.80, 0.15, 0.62, 0.55, 0.30, 0.22, 0.25], send=0.50, level=0.58)]),
 ("HOUSE", [   # classic / deep house: warm 808 kick with H.SAW attack, crisp clap, 6-square hats, FM tom, cowbell, stereo WT stab
   V("KICK", note=33, st="KICK 808", mac=[0.24, 0.48, 0.40, 0.35, 0.08, 0.30, 0.40, 0.12], adecp=0.58, curve=0.3, clip=0.18, send=0.03, level=0.84,
     ex=dict(TICK=0.32, TTYPE="H.SAW", TTONE=0.55, TDEC=0.22)),
   V("SNARE", note=53, st="WIRE SNARE", mac=[0.48, 0.22, 0.70, 0.28, 0.62, 0.50, 0.25, 0.18], adec=0.26, send=0.32, level=0.76),
   V("CLAP", note=48, st="CLAP BURST", mac=[0.55, 0.22, 0.62, 0.48, 0.42, 0.48, 0.12, 0.65], adec=0.65, send=0.48, level=0.78),
   V("CHAT", note=64, st="CYMBAL 6", mac=[0.72, 0.62, 0.78, 0.30, 0.10, 0.40, 0.20, 0.10], adec=0.06, choke=1, pan=0.14, send=0.14, level=0.74),
   V("OHAT", note=64, st="CYMBAL 6", mac=[0.72, 0.62, 0.75, 0.38, 0.52, 0.40, 0.25, 0.15], adec=0.38, choke=1, pan=-0.14, send=0.30, level=0.55),
   V("TOM", note=43, st="FM TOM", mac=[0.42, 0.48, 0.22, 0.25, 0.15, 0.45, 0.42, 0.22], pan=-0.25, send=0.32, level=0.72),
   V("COWBL", note=60, st="FM COWBELL", mac=[0.56, 0.33, 0.78, 0.62, 0.55, 0.28, 0.28, 0.30], pan=0.28, send=0.35, level=0.56),
   V("STAB", note=48, table="MO SAW-SQR", st="WT STAB", mac=[0.35, 0.32, 0.62, 0.32, 0.25, 0.55, 0.45, 0.38], adecp=0.55, send=0.48, level=0.58, vmod=[("MACRO 3", 0.5)], pmod=[("MACRO 5", 0.7)])]),
 ("AFRO", [   # organic / polyrhythmic perc: warm sub kick, high & low membranes, handclap, shaker, woodblock rim, kalimba chime
   V("KICK", note=33, st="KICK SUB", mac=[0.85, 0.28, 0.26, 0.48, 0.20, 0.35, 0.22, 0.12], adecp=0.50, send=0.05, level=0.82),
   V("DJEMB", note=57, st="MEMBRANE", mac=[0.55, 0.42, 0.48, 0.42, 0.32, 0.22, 0.45, 0.30], adecp=0.58, send=0.32, level=0.76),
   V("CLAP", note=48, st="CLAP BURST", mac=[0.45, 0.28, 0.52, 0.45, 0.35, 0.38, 0.20, 0.55], adec=0.50, send=0.42, level=0.74),
   V("SHAKR", note=60, st="SHAKER", mac=[0.16, 0.72, 0.68, 0.62, 0.28, 0.52, 0.58, 0.75], choke=1, pan=0.20, send=0.22, level=0.60),
   V("MARAC", note=62, st="SHAKER", mac=[0.32, 0.78, 0.75, 0.48, 0.20, 0.45, 0.42, 0.70], choke=1, pan=-0.22, send=0.32, level=0.54),
   V("CONGA", note=44, st="MEMBRANE", mac=[0.35, 0.50, 0.52, 0.35, 0.45, 0.28, 0.35, 0.25], adecp=0.65, pan=-0.30, send=0.32, level=0.76),
   V("WOOD", note=62, st="TICK RIM", mac=[0.50, 0.22, 0.68, 0.65, 0.72, 0.55, 0.25, 0.28], pan=0.28, send=0.40, level=0.66,
     ex=dict(TICK=0.35, TTYPE="BURST", TTONE=0.65, TDEC=0.18)),
   V("KALIM", note=55, st="FM CHIME", mac=[0.52, 0.35, 0.38, 0.42, 0.15, 0.25, 0.52, 0.55], pan=-0.15, send=0.50, level=0.58, vmod=[("MACRO 4", 0.5)])]),
 ("RAVE", [   # breakbeat / rave / square 303: hard punch kick, crunchy wire snare, room clap, FM hat + ring ride, XMOD tom, square 303
   V("KICK", note=33, st="PUNCH KICK", mac=[0.20, 0.72, 0.35, 0.32, 0.50, 0.55, 0.42, 0.38], curve=0.45, clip=0.35, send=0.03, level=0.84,
     ex=dict(TICK=0.40, TTYPE="PULSE", TTONE=0.60, TDEC=0.20)),
   V("SNARE", note=52, st="WIRE SNARE", mac=[0.46, 0.28, 0.85, 0.34, 0.58, 0.55, 0.55, 0.28], adec=0.32, clip=0.25, send=0.35, level=0.80),
   V("CLAP", note=48, st="CLAP ROOM", mac=[0.60, 0.38, 0.50, 0.55, 0.35, 0.45, 0.40, 0.10], adec=0.55, send=0.45, level=0.78),
   V("CHAT", note=64, st="FM HAT", mac=[0.66, 0.75, 0.14, 0.78, 0.38, 0.12, 0.45, 0.62], choke=1, pan=0.15, send=0.15, level=0.60),
   V("RIDE", note=62, st="RING RIDE", mac=[0.72, 0.65, 0.72, 0.48, 0.35, 0.48, 0.30, 0.52], choke=1, pan=-0.18, send=0.32, level=0.50),
   V("TOM", note=42, st="XMOD TOM", mac=[0.38, 0.50, 0.58, 0.22, 0.62, 0.38, 0.42, 0.32], pan=-0.25, send=0.32, level=0.74),
   V("RIM", note=62, st="RING RIM", mac=[0.68, 0.58, 0.72, 0.72, 0.22, 0.32, 0.62, 0.42], pan=0.28, send=0.35, level=0.64),
   B303("303", bwave="SQUARE", cut=0.24, bres=0.82, env=0.62, bdec=0.22, acc=0.75, glide=0.40)]),
 ("CHORD", [   # melodic groovebox: tight drums + sliding 808 sub on track 6 + wavetable pluck on 7 + warm Maj7 poly chord on 8
   V("KICK", note=33, st="PUNCH KICK", mac=[0.24, 0.58, 0.28, 0.14, 0.50, 0.46, 0.28, 0.38], curve=0.3, clip=0.18, send=0.04, level=0.82),
   V("SNARE", note=53, st="FM SNARE", mac=[0.46, 0.55, 0.12, 0.65, 0.62, 0.28, 0.52, 0.48], adec=0.26, send=0.32, level=0.76),
   V("CLAP", note=48, st="CLAP BURST", mac=[0.50, 0.25, 0.58, 0.48, 0.42, 0.42, 0.15, 0.60], adec=0.60, send=0.45, level=0.74),
   V("SHAKR", note=60, st="SHAKER", mac=[0.14, 0.75, 0.70, 0.60, 0.25, 0.50, 0.55, 0.75], choke=1, pan=0.16, send=0.16, level=0.58),
   V("OHAT", note=62, st="FM HAT", mac=[0.60, 0.65, 0.25, 0.74, 0.35, 0.42, 0.38, 0.55], choke=1, pan=-0.16, send=0.28, level=0.52),
   V("SUB8", note=36, st="808 SUB", mac=[0.58, 0.25, 0.28, 0.18, 0.25, 0.38, 0.55, 0.25], curve=0.45, clip=0.22, send=0.05, level=0.76),
   V("PLUCK", note=60, table="HARMONIC", st="WT PLUCK", mac=[0.34, 0.25, 0.48, 0.28, 0.68, 0.58, 0.45, 0.35], adecp=0.55, pan=0.25, send=0.48, level=0.62),
   V("CHORD", note=48, table="MO TRI-SIN", st="POLY CHORD", mac=[0.62, 0.40, 0.65, 0.20, 0.06, 0.50, 0.25, 0.55], adecp=0.70, send=0.55, level=0.55, vmod=[("MACRO 3", 0.5)], pmod=[("MACRO 3", 0.75)])]),
]
for _, vs in KITS:   # a DRUM SOUND left open: the track role's drum
    for t, (_, p) in enumerate(vs):
        if p[P["SSND"]] < 0: p[P["SSND"]] = ROLE_SND[t] / 9

def beat(name, bpm, swing, rows, lens=None, rates=None, notes=None):
    # notes: {track: "0 0 12 . 3 12s ..."}: semitones from the track's pitch per step, s = slide, . = no note
    return (name, bpm, swing, rows, lens or [16] * 8, rates or [1.0] * 8, notes or {})

# x hit  X accent  o soft  g ghost  2 3 4 ratchets  ? half the time  . rest
BEATS = [
 beat("HOUSE", 124, 0.10, ["x...x...x...x...", "................", "....x.......x...", "o.oo.oo.o.oo.oo.", "..x...x...x...x.", "................", "......o.......o.", "..............x."]),
 beat("BOOM BAP", 90, 0.40, ["x......xx.....x.", "....X.......X...", "................", "x.o.x.o.x.oxx.o.", "..............x.", "................", "...g......g.....", "x..............."]),
 beat("TRAP", 140, 0.0, ["x......x..x.....", "........X.......", "........x.......", "x.x.x.x.2.x.x3x.", "..............o.", "...........x..x.", "......o.........", "............x..."]),
 beat("ELECTRO", 118, 0.05, ["x......x..x.....", "....X.......X...", "....x.......x...", "x.xxx.xxx.xxx.xx", "................", "......x....x....", "..x.....x.x.....", ".......x........"]),
 beat("FUNK", 100, 0.18, ["x.x...x...x..x..", "....X..g.g..X..g", "................", "x.x.x.x.x.x.x.x.", "......x.........", "................", ".o.....o.....o..", "................"]),
 beat("BREAK", 96, 0.12, ["x.x.......xx....", "....X..g.g..X..g", "................", "x.x.x.x.x.x.x.x.", ".............x..", "................", "..g.......g.....", "................"]),
 beat("DNB", 174, 0.0, ["x.........x.....", "....X.......X...", "................", "x.x.x.x.x.x.x.x.", "......o.........", "................", "g...g.g.g...g.g.", "................"]),
 beat("JUNGLE", 165, 0.05, ["x.x.......x..x..", "....X..g.gx.X..g", "................", "x.xox.xox.xox.xo", "..............o.", "...........o....", "................", "x..............."]),
 beat("DEMBOW", 96, 0.0, ["x...x...x...x...", "...x..x....x..x.", "................", "x.x.x.x.x.x.x.x.", "................", "......o.......o.", "..o...o...o...o.", "................"]),
 beat("HALF TIME", 140, 0.0, ["x.........x.....", "........X.......", "........x.......", "x...x...x...x...", "..x.......x.....", ".............x.x", "......?.........", ".......x........"]),
 beat("TECHNO", 130, 0.0, ["x...x...x...x...", "................", "....x.......x...", "..x...x...x...x.", "................", "x....x....", "x..x.x..x.x.", "..............o."], lens=[16, 16, 16, 16, 16, 10, 12, 16]),
 beat("LOFI", 82, 0.50, ["x.......x.x.....", "....X.......X...", "................", "x.xox.xox.xox.xo", "................", "................", "......g.....g...", "x..............."]),
 beat("2-STEP", 132, 0.25, ["x......x..x.....", "....X.......X...", "....o.......o...", "..x...x...x...x.", "................", "................", ".o....o..o......", "................"]),
 beat("MOTORIK", 120, 0.0, ["x.x...x.x.x...x.", "....X.......X...", "................", "x.x.x.x.x.x.x.x.", "................", "................", "....o.......o...", "................"]),
 beat("BOSSA", 118, 0.08, ["x..xx..xx..xx..x", "................", "................", "x.x.x.x.x.x.x.x.", "................", "................", "x..x..x...x..x..", "................"]),
 beat("POLY", 110, 0.0, ["x...x...x...x...", "....x.......x...", "................", "x..x..x...x..x..", "................", "x..x..x..x..", "x.x.x..", "x...."], lens=[16, 16, 16, 16, 16, 12, 7, 5]),

 beat("ACID", 128, 0.06, ["x...x...x...x...", "................", "....x.......x...", "..x...x...x...x.", "......x.......x.", "................", "...x......x.....", "xxXx.xXxx.Xxx.Xx"],
      notes={7: "0 0 12 0 . 3 12s 0 0 . 7 5s 3 . 12 10s"}),
 beat("SQUELCH", 120, 0.12, ["x..x..x...x..x..", "....X.......X...", "................", "x.x.x.x.x.x.x.x.", "..............x.", "................", "......g.........", "x.xX.xx.xXx.x.xX"],
      notes={7: "0 . 0 12s . -2 0 . 3 7s 5 . 0 . -5 0s"}),
 beat("DUB", 118, 0.14, ["x...x...x...x...", "................", "....o.......?...", "..x...x...x...x.", "......o.......o.", ".............?..", "...?......o.....", "x.....o...x...o."],
      notes={7: "0 . . . . . 0 . . . 3 . . . -2 ."}),
 beat("UKG", 132, 0.38, ["x......x..x.....", "....X..g....X...", "....o.......o..g", "..x.2.x...x.o.x.", "......o.......x.", "..............o.", ".o....o..g..o...", "x..x..o..x..o.o."],
      notes={7: "0 . . 0 . . 3 . . 5 . . 3 . -2 ."}),
 beat("AMAPIANO", 113, 0.16, ["x...x...x...x...", "................", "....o.......o...", "xoxoxoxoxoxoxoxo", "..............o.", "...x..x...x.x.ox", "..o....o..o.....", "x.....x........."],
      notes={5: ". . . 0 . . 0 . . . 3 . 0 . -2 0", 7: "0 . . . . . 5 . . . . . . . . ."}),
 beat("FOOTWORK", 160, 0.0, ["x..x..x.x..x..x.", "....X.......X...", "......x.......x.", "x.2.x.x.x.3.x.x.", "..............o.", "..x...o...2...o.", "........g...g...", "x.....x...x....."]),
 beat("AFROBEAT", 112, 0.10, ["x..x..x...x.....", "....o..x....o...", "....x.......x...", "xoxoxoxoxoxoxoxo", "......o.......o.", "x..o.x..o.x.", "x..x..x...x.x...", "x.....o........."],
      lens=[16, 16, 16, 16, 16, 12, 16, 16], notes={7: "0 . . . . . 7 . . . . . . . . ."}),
 beat("GLITCH", 134, 0.0, ["x.....x..x...2..", "....X..g....3...", "......o...x.", "x.2.o.x.4.?ox.x.", ".............?..", "x..o..x.o.", "x.o.?x.", "x.o.x.o..xx.x.o."],
      lens=[16, 16, 12, 16, 16, 10, 7, 16], notes={7: "0 . 7 . 12 . 3 . . 5 10 . 0 . -2 ."}),
 beat("ACID 2", 136, 0.04, ["x...x...x...x...", "................", "....x.......x...", "o.x.o.x.o.x.o.x.", "..x...x...x...x.", "................", "...o......o...g.", "xxXxx.XxxxXxx.Xx"],
      notes={7: "0 0 12s 0 1 . 12s 7 0 0 10s 7 3 . 1s 0"}),
]
STEPCODE = {".": (0, 0, 1, 100), "x": (1, 108, 1, 100), "X": (1, 127, 1, 100), "o": (1, 78, 1, 100), "g": (1, 46, 1, 100),
            "2": (1, 100, 2, 100), "3": (1, 96, 3, 100), "4": (1, 92, 4, 100), "?": (1, 96, 1, 50)}

out = ["// generated by tools/gen_presets.py: edit there", "#define NKIT %d" % len(KITS), "#define NBEAT %d" % len(BEATS), "#define PRESET_DATA __attribute__((unused)) static const   // not every file that includes this uses every table",
       "PRESET_DATA char* KIT_NAMES[NKIT] = {%s};" % ", ".join('"%s"' % k[0] for k in KITS),
       "PRESET_DATA char* KIT_TRACK[NKIT][8] = {%s};" % ", ".join("{" + ", ".join('"%s"' % v[0] for v in k[1]) + "}" for k in KITS),
       "PRESET_DATA float KIT_P[NKIT][8][%d] = {" % NP]
for _, vs in KITS:
    assert len(vs) == 8
    out.append("\t{" + ", ".join("{" + ", ".join("%.4ff" % x for x in v[1]) + "}" for v in vs) + "},")
out.append("};")
out.append("typedef struct { const char* name; int bpm; float swing; u8 len[8]; float rate[8]; const char* row[8]; u8 note[8][16]; } BeatDef;   // note: 0 none, else MIDI (60 = as tuned), +128 = slide")
out.append("PRESET_DATA BeatDef BEATS[NBEAT] = {")
def notecodes(txt):
    out = []
    for tok in txt.split():
        if tok == ".": out.append(0); continue
        sl = tok.endswith("s"); n = 60 + int(tok.rstrip("s")); out.append(n + (128 if sl else 0))
    assert len(out) <= 16
    return out + [0] * (16 - len(out))
for name, bpm, sw, rows, lens, rates, notes in BEATS:
    assert len(rows) == 8, name
    for r, l in zip(rows, lens): assert len(r) == l and all(c in STEPCODE for c in r), (name, r)
    nc = "{" + ", ".join("{" + ", ".join(map(str, notecodes(notes.get(t, "")))) + "}" for t in range(8)) + "}"
    out.append('\t{"%s", %d, %.2ff, {%s}, {%s}, {%s}, %s},' % (name, bpm, sw, ", ".join(map(str, lens)), ", ".join("%.2ff" % x for x in rates), ", ".join('"%s"' % r for r in rows), nc))
out.append("};")
open(os.path.join(os.path.dirname(__file__), "..", "src", "presets.h"), "w").write("\n".join(out) + "\n")
print("kits", len(KITS), "beats", len(BEATS))
