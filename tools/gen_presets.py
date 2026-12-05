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
         DIR=48, RNDSTP=49, TSWING=50, DICE=51, GATE=52, DRIFT=53, QTIZE=54, TRANSP=55, BUS=56, SCK=57, TRINIT=58,
         SCDUCK=59, PATVOL=60, MNOTE=61, EXINIT=63,
         O2=64, O2TAB=65, O2POS=66, O2SEMI=67, O2FINE=68, O2SCAN=69, O2STIME=70, O2SMODE=71,
         O1SMODE=72, O2DEC=73, O2FM=74, NTYPE=75, TICK=76, TTONE=77, TDEC=78, TTYPE=79,
         FTYPE=80, FCUT=81, FRES=82, FGAIN=83, FENV=84, FATK=85, FDEC=86, FKEY=87,
         MDEST=88, MAMT=89, MATK=90, MDEC=91, MLOOP=92, MDEL=93, MDEST2=94, MAMT2=95,
         STRUCT=96, LEGATO=97, SGLIDE=98, M1=104, AATK=112, ADEC=113, AREL=114, ACURV=115, ACLIP=116,
         VTHRS=117, ASPD=118, WTFREE=119,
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
          st="OFF", mac=None, adec=None, adecp=None, aatk=0.0, arel=0.0, curve=0.0, clip=0.0, legato=0, sglide=0.0, vmod=None, pmod=None, bus=0,
          drift=0.0, vthrs=0.0, aspd=0.0, wtfree=0):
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
    p[P["DICE"]] = 1.0; p[P["DRIFT"]] = drift; p[P["TRANSP"]] = 0.5; p[P["TRINIT"]] = 1.0
    p[P["SCDUCK"]] = 1.0; p[P["PATVOL"]] = 0.75; p[P["MNOTE"]] = 0.0; p[P["EXINIT"]] = 1.0
    # Phase 1 defaults: OSC 2 off, filter OFF, mod envelope at 0
    for k, v in dict(O2SEMI=0.5, O2FINE=0.5, O2SCAN=0.5, O2STIME=0.5, O2DEC=0.5, TTONE=0.6, TDEC=0.4, FCUT=0.8, FRES=0.2, FGAIN=0.5, FENV=0.5, FDEC=0.4, MAMT=0.5, MDEC=0.4, MAMT2=0.5).items(): p[P[k]] = v
    # MOLA: the Sound Structure (macros raw 0..1; adec in seconds), AMP, velocity / pressure mods
    for k in range(8): p[P["M1"] + k] = 0.5
    p[P["ADEC"]] = 0.5; p[P["V1A"]] = p[P["V2A"]] = p[P["P1A"]] = p[P["P2A"]] = 0.5
    p[P["VTHRS"]] = vthrs; p[P["ASPD"]] = aspd; p[P["WTFREE"]] = float(wtfree)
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
        elif k == "NTYPE": v = ["WHITE", "PINK", "BROWN", "PURPLE", "RES", "CLK8"].index(v) / 5
        elif k == "TTYPE": v = ["SINE", "PULSE", "H.SAW", "BURST", "CLICK", "SNAP", "METAL", "WOOD", "ZAP", "CRACK"].index(v) / 9
        elif k == "MDEST": v = MDESTS.index(v) / (len(MDESTS) - 1)
        elif k == "MDEST2": v = 0.0 if v == "OFF" else (1 + MDESTS.index(v)) / len(MDESTS)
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
 ("808", [   # TR-808 rebuilt on Butter: Sound Structures, 6-square metallic hats, Tick transient, 4D vel/pressure, gliding 808 sub
   V("KICK", note=33, st="KICK 808", mac=[0.24, 0.44, 0.45, 0.22, 0.05, 0.25, 0.45, 0.04], adecp=0.72, curve=0.35, clip=0.18, send=0.04, level=0.88,
     vthrs=0.45, aspd=0.30, vmod=[("MACRO 3", 0.55)], pmod=[("MACRO 4", 0.65)],
     ex=dict(TICK=0.22, TTYPE="PULSE", TTONE=0.38, TDEC=0.18)),
   V("SNARE", note=56, st="SNARE RES", mac=[0.48, 0.52, 0.72, 0.60, 0.42, 0.62, 0.35, 0.15], adecp=0.48, send=0.30, level=0.78,
     vmod=[("MACRO 4", 0.45)], pmod=[("MACRO 2", 0.55)], aspd=0.25,
     ex=dict(TICK=0.25, TTYPE="BURST", TTONE=0.58, TDEC=0.18)),
   V("CLAP", note=48, st="CLAP BURST", mac=[0.50, 0.24, 0.58, 0.48, 0.44, 0.45, 0.12, 0.62], adec=0.58, send=0.45, level=0.80,
     vthrs=0.40, vmod=[("MACRO 8", 0.50)], ex=dict(FTYPE="LPF", FCUT=0.82, FRES=0.18)),
   V("CHAT", note=64, st="CYMBAL 6", mac=[0.66, 0.56, 0.72, 0.34, 0.16, 0.48, 0.28, 0.12], adec=0.065, choke=1, pan=0.15, send=0.15, level=0.84,
     wtfree=1, vmod=[("MACRO 2", 0.35)]),
   V("OHAT", note=64, st="CYMBAL 6", mac=[0.66, 0.60, 0.72, 0.35, 0.32, 0.48, 0.34, 0.14], adec=0.44, choke=1, pan=-0.15, send=0.30, level=0.64,
     wtfree=1, aspd=0.30, pmod=[("MACRO 7", 0.65)]),
   V("TOM", note=42, st="MEMBRANE", mac=[0.36, 0.48, 0.42, 0.32, 0.15, 0.10, 0.14, 0.25], adecp=0.58, pan=-0.3, send=0.30, level=0.78,
     drift=0.08, vmod=[("MACRO 4", 0.45)]),
   V("COWBL", note=60, st="FM COWBELL", mac=[0.55, 0.33, 0.78, 0.60, 0.56, 0.32, 0.28, 0.30], pan=0.25, send=0.30, level=0.60,
     vmod=[("MACRO 7", 0.55)]),
   V("808", note=36, st="808 SUB", mac=[0.62, 0.28, 0.28, 0.15, 0.18, 0.42, 0.58, 0.24], curve=0.45, clip=0.25, send=0.06, level=0.76,
     vel=0.45, vthrs=0.50, aspd=0.35, vmod=[("MACRO 3", 0.60)], pmod=[("MACRO 7", 0.70)])]),
 ("909", [   # TR-909 rebuilt: punchy swept kick w/ H.SAW tick, crisp wire snare, room clap, 6-bit crushed hats & shimmering ride
   V("KICK", note=33, st="PUNCH KICK", mac=[0.20, 0.68, 0.32, 0.28, 0.50, 0.52, 0.38, 0.38], curve=0.40, clip=0.32, send=0.04, level=0.86,
     vthrs=0.45, aspd=0.30, vmod=[("MACRO 4", 0.55)], pmod=[("MACRO 8", 0.45)],
     ex=dict(TICK=0.38, TTYPE="H.SAW", TTONE=0.58, TDEC=0.22)),
   V("SNARE", note=53, st="WIRE SNARE", mac=[0.48, 0.24, 0.80, 0.32, 0.60, 0.50, 0.36, 0.24], adec=0.28, clip=0.18, send=0.32, level=0.80,
     vmod=[("MACRO 3", 0.50)], ex=dict(TICK=0.32, TTYPE="BURST", TTONE=0.64, TDEC=0.18)),
   V("CLAP", note=48, st="CLAP ROOM", mac=[0.58, 0.38, 0.48, 0.54, 0.36, 0.46, 0.45, 0.08], adec=0.56, send=0.48, level=0.80,
     vmod=[("MACRO 7", 0.45)]),
   V("CHAT", note=66, st="CYMBAL 6", mac=[0.74, 0.68, 0.78, 0.36, 0.22, 0.44, 0.32, 0.12], adec=0.065, crush=0.42, choke=1, pan=0.15, send=0.15, level=0.66,
     wtfree=1, vmod=[("MACRO 7", 0.45)]),
   V("OHAT", note=66, st="CYMBAL 6", mac=[0.74, 0.65, 0.76, 0.40, 0.28, 0.44, 0.38, 0.14], adec=0.46, crush=0.42, choke=1, pan=-0.15, send=0.30, level=0.58,
     wtfree=1, aspd=0.30, pmod=[("MACRO 2", 0.55)]),
   V("TOM", note=43, st="FM TOM", mac=[0.44, 0.56, 0.24, 0.32, 0.18, 0.42, 0.46, 0.22], pan=-0.3, send=0.32, level=0.78,
     vmod=[("MACRO 2", 0.50)]),
   V("RIM", note=64, st="TICK RIM", mac=[0.30, 0.22, 0.68, 0.72, 0.55, 0.42, 0.30, 0.22], pan=0.3, send=0.40, level=0.66,
     vmod=[("MACRO 4", 0.50)], ex=dict(TICK=0.35, TTYPE="H.SAW", TTONE=0.72, TDEC=0.15)),
   V("RIDE", note=62, st="RING RIDE", mac=[0.74, 0.68, 0.72, 0.52, 0.34, 0.56, 0.30, 0.52], crush=0.35, pan=0.3, send=0.35, level=0.54,
     wtfree=1, aspd=0.40, pmod=[("MACRO 4", 0.65)])]),
 ("606", [   # TR-606 rebuilt: lean tight kick w/ CLICK tick, crisp snare, sizzling thin 6-square hats & cymbal, dual membrane toms
   V("KICK", note=35, st="KICK 808", mac=[0.30, 0.32, 0.50, 0.24, 0.08, 0.18, 0.52, 0.08], adecp=0.48, clip=0.20, send=0.04, level=0.86,
     vthrs=0.45, vmod=[("MACRO 3", 0.50)], ex=dict(TICK=0.36, TTYPE="CLICK", TTONE=0.68, TDEC=0.14)),
   V("SNARE", note=59, st="WIRE SNARE", mac=[0.54, 0.18, 0.82, 0.26, 0.66, 0.48, 0.28, 0.18], adec=0.22, send=0.30, level=0.78,
     vmod=[("MACRO 3", 0.45)], ex=dict(TICK=0.28, TTYPE="BURST", TTONE=0.70, TDEC=0.15)),
   V("SNAP", note=64, st="TICK RIM", mac=[0.60, 0.20, 0.72, 0.74, 0.50, 0.35, 0.35, 0.18], send=0.35, level=0.70,
     vmod=[("MACRO 4", 0.45)], ex=dict(TICK=0.35, TTYPE="BURST", TTONE=0.72, TDEC=0.14)),
   V("CHAT", note=67, st="CYMBAL 6", mac=[0.78, 0.76, 0.82, 0.30, 0.24, 0.40, 0.38, 0.08], adec=0.05, choke=1, pan=0.15, send=0.15, level=0.74,
     wtfree=1, vmod=[("MACRO 7", 0.45)]),
   V("OHAT", note=67, st="CYMBAL 6", mac=[0.78, 0.74, 0.80, 0.36, 0.36, 0.40, 0.45, 0.10], adec=0.36, choke=1, pan=-0.15, send=0.30, level=0.62,
     wtfree=1, aspd=0.30, pmod=[("MACRO 5", 0.55)]),
   V("L.TOM", note=48, st="MEMBRANE", mac=[0.42, 0.36, 0.48, 0.28, 0.12, 0.12, 0.10, 0.25], adecp=0.45, pan=-0.3, send=0.30, level=0.78,
     vmod=[("MACRO 1", 0.45)]),
   V("H.TOM", note=56, st="MEMBRANE", mac=[0.46, 0.34, 0.50, 0.28, 0.14, 0.14, 0.10, 0.28], adecp=0.40, pan=0.3, send=0.30, level=0.74,
     vmod=[("MACRO 1", 0.45)]),
   V("CYMB", note=65, st="RING RIDE", mac=[0.78, 0.74, 0.76, 0.58, 0.25, 0.52, 0.35, 0.58], pan=0.2, send=0.40, level=0.54,
     wtfree=1, ex=dict(MDEL=0.35, MDEST2="MACRO 4", MAMT2=0.75, MDEC=0.55))]),
 ("CHIP", [   # Syrup chip drums rebuilt: authentic GB LFSR + 4-bit CHIP crush, plus STEP-scan dual WT, PULSE tick & chiptune arp chord
   V("KICK", table="CR SQUARE", pos=0.2, scan=0.6, sweep=0.05, wave=0.35, note=29.5, drop=36, fall=0.16, shape=1.0, body=0.9, decay=0.65, crush=0.05, send=0.05, level=0.80,
     vmod=[("O1 POS", 0.55)], ex=dict(O1SMODE="STEP 4", TICK=0.35, TTYPE="PULSE", TTONE=0.52, TDEC=0.16)),
   V("SNARE", note=57, shape=1.0, body=0.48, decay=0.08, noise=0.95, ndec=0.38, color=9000, mode="GB", crush=0.05, send=0.30, level=0.74,
     vmod=[("N.COLOR", 0.40)], ex=dict(O2=0.35, O2TAB="CR TRI", O2SEMI=12, O2DEC=0.22, TICK=0.30, TTYPE="BURST", TTONE=0.68, TDEC=0.15)),
   V("CLAP", noise=1.0, ndec=0.25, color=12000, mode="GB", burst=3, crush=0.05, send=0.40, level=0.72,
     ex=dict(FTYPE="BPF", FCUT=0.66, FRES=0.35, FENV=0.72, FDEC=0.28)),
   V("CHAT", noise=0.82, ndec=0.06, color=30000, mode="GB7", crush=0.05, choke=1, pan=0.2, send=0.15, level=0.58,
     wtfree=1, vmod=[("N.COLOR", 0.35)]),
   V("OHAT", noise=0.78, ndec=0.55, color=30000, mode="GB7", crush=0.05, choke=1, pan=-0.2, send=0.25, level=0.50,
     wtfree=1, aspd=0.25, pmod=[("N.COLOR", -0.45)]),
   V("TOM", note=45, drop=14, fall=0.14, shape=1.0, body=0.85, decay=0.34, crush=0.05, pan=-0.25, send=0.30, level=0.72,
     ex=dict(O2=0.40, O2TAB="DT PULSE", O2SEMI=7, O2SCAN=0.85, O2SMODE="STEP 4", O2STIME=0.25, O2DEC=0.32)),
   V("BLIP", note=72, table="CR SQUARE", st="WT PLUCK", mac=[0.24, 0.25, 0.65, 0.28, 0.76, 0.62, 0.35, 0.28], adecp=0.45, crush=0.05, pan=0.3, send=0.45, level=0.58,
     vmod=[("MACRO 5", 0.50)], ex=dict(O1SMODE="STEP 8")),
   V("ARP", note=55, table="DT PULSE", st="POLY CHORD", mac=[0.42, 0.30, 0.72, 0.25, 0.02, 0.35, 0.35, 0.55], adecp=0.55, crush=0.05, send=0.48, level=0.52,
     aspd=0.30, pmod=[("MACRO 3", 0.65)],
     ex=dict(MDEST="O1 POS", MAMT=0.78, MATK=0.05, MDEC=0.22, MLOOP=1.0, MDEST2="CUTOFF", MAMT2=0.65))]),
 ("DUST", [   # Dusty MPC / Lo-Fi rebuilt: organic DRIFT, crushed sub kick, pink/brown snares, warm Rhodes chord w/ tape wobble
   V("KICK", note=31, st="KICK SUB", mac=[0.88, 0.30, 0.32, 0.45, 0.24, 0.45, 0.32, 0.38], adecp=0.52, crush=0.22, send=0.08, level=0.86,
     drift=0.14, vthrs=0.45, vmod=[("MACRO 8", 0.55)], ex=dict(FTYPE="LPF", FCUT=0.58, FRES=0.22)),
   V("SNARE", note=49, st="SNARE RES", mac=[0.44, 0.48, 0.68, 0.62, 0.44, 0.52, 0.35, 0.22], adecp=0.48, crush=0.24, send=0.40, level=0.78,
     drift=0.18, vmod=[("MACRO 4", 0.45)], ex=dict(NTYPE="PINK", FTYPE="LPF", FCUT=0.68, FRES=0.25)),
   V("SNAP", note=52, st="CLAP ROOM", mac=[0.42, 0.28, 0.58, 0.62, 0.42, 0.32, 0.35, 0.14], adec=0.36, crush=0.22, send=0.45, level=0.74,
     drift=0.16, ex=dict(FTYPE="LPF", FCUT=0.72, FRES=0.20)),
   V("CHAT", note=60, st="SHAKER", mac=[0.14, 0.68, 0.64, 0.64, 0.28, 0.52, 0.56, 0.80], crush=0.28, choke=1, pan=0.2, send=0.20, level=0.76,
     drift=0.22, wtfree=1, vmod=[("MACRO 2", 0.40)]),
   V("SHAKR", note=62, st="SHAKER", mac=[0.28, 0.66, 0.60, 0.55, 0.22, 0.48, 0.44, 0.72], crush=0.26, choke=1, pan=-0.2, send=0.28, level=0.54,
     drift=0.20, wtfree=1),
   V("TOM", note=41, st="MEMBRANE", mac=[0.32, 0.55, 0.46, 0.32, 0.18, 0.14, 0.18, 0.24], adecp=0.56, crush=0.24, pan=-0.3, send=0.40, level=0.76,
     drift=0.14, ex=dict(FTYPE="LPF", FCUT=0.56, FRES=0.20)),
   V("RIM", note=64, st="TICK RIM", mac=[0.32, 0.22, 0.64, 0.62, 0.52, 0.42, 0.28, 0.20], crush=0.24, pan=0.3, send=0.45, level=0.64,
     drift=0.16, ex=dict(TICK=0.30, TTYPE="H.SAW", TTONE=0.55, TDEC=0.16)),
   V("CHORD", note=48, table="MO VOWEL", st="POLY CHORD", mac=[0.42, 0.36, 0.52, 0.22, 0.08, 0.48, 0.30, 0.55], adecp=0.64, crush=0.20, send=0.52, level=0.56,
     drift=0.12, aspd=0.45, vmod=[("MACRO 3", 0.45)], pmod=[("MACRO 3", 0.75)],
     ex=dict(MDEL=0.22, MDEST="PITCH", MAMT=0.54, MATK=0.35, MDEC=0.42, MLOOP=1.0, MDEST2="CUTOFF", MAMT2=0.58))]),
 ("TRAP", [   # Modern Trap rebuilt: seismic sliding 808 SUB, razor wire snare, WTFREE rolling FM hats, punch top kick, dark FM bell
   V("808", note=33, st="808 SUB", mac=[0.76, 0.26, 0.42, 0.22, 0.25, 0.48, 0.56, 0.28], curve=0.55, clip=0.35, send=0.05, level=0.84, xy=0.6,
     vthrs=0.50, aspd=0.30, vmod=[("MACRO 3", 0.60)], pmod=[("MACRO 7", 0.70)],
     ex=dict(TICK=0.26, TTYPE="PULSE", TTONE=0.42, TDEC=0.18)),
   V("SNARE", note=55, st="WIRE SNARE", mac=[0.50, 0.22, 0.85, 0.28, 0.68, 0.55, 0.38, 0.22], adec=0.26, clip=0.22, send=0.35, level=0.80,
     vmod=[("MACRO 3", 0.50)], ex=dict(TICK=0.36, TTYPE="CLICK", TTONE=0.76, TDEC=0.14)),
   V("CLAP", note=48, st="CLAP BURST", mac=[0.55, 0.26, 0.62, 0.48, 0.48, 0.52, 0.14, 0.72], adec=0.62, clip=0.18, send=0.52, level=0.82,
     vmod=[("MACRO 8", 0.50)]),
   V("CHAT", note=65, st="FM HAT", mac=[0.66, 0.72, 0.14, 0.80, 0.32, 0.08, 0.42, 0.62], choke=1, pan=0.1, send=0.15, level=0.66,
     wtfree=1, vmod=[("MACRO 4", 0.40)]),
   V("OHAT", note=65, st="CYMBAL 6", mac=[0.70, 0.66, 0.78, 0.32, 0.24, 0.46, 0.32, 0.12], adec=0.34, choke=1, pan=-0.1, send=0.30, level=0.62,
     wtfree=1),
   V("KICK2", note=36, st="PUNCH KICK", mac=[0.18, 0.70, 0.28, 0.30, 0.52, 0.56, 0.48, 0.26], curve=0.35, clip=0.32, send=0.05, level=0.82,
     vmod=[("MACRO 4", 0.50)], ex=dict(TICK=0.40, TTYPE="H.SAW", TTONE=0.64, TDEC=0.16)),
   V("PERC", note=62, st="TICK RIM", mac=[0.22, 0.22, 0.66, 0.68, 0.62, 0.48, 0.32, 0.24], pan=0.35, send=0.45, level=0.68,
     vmod=[("MACRO 3", 0.45)], ex=dict(TICK=0.30, TTYPE="PULSE", TTONE=0.62, TDEC=0.16)),
   V("BELL", note=62, st="FM CHIME", mac=[0.56, 0.71, 0.48, 0.56, 0.18, 0.38, 0.58, 0.62], send=0.58, level=0.54,
     aspd=0.40, pmod=[("MACRO 4", 0.65)],
     ex=dict(MDEL=0.28, MDEST2="MACRO 8", MAMT2=0.76, MDEC=0.52))]),
 ("WAVES", [   # Dual-Wavetable showcase rebuilt: 64 tables, 16 scan modes, WTFREE, dual Mod Env targets, stereo WT STAB & POLY CHORD
   V("KICK", table="FORMANT", pos=0.05, scan=0.85, sweep=0.04, wave=0.55, fm=0.22, note=30, drop=28, fall=0.04, body=0.82, decay=0.48, click=0.18, drive=0.28, send=0.06, level=0.84, xy=0.5,
     vthrs=0.40, aspd=0.30, vmod=[("FM", 0.50)], pmod=[("O1 POS", 0.70)],
     ex=dict(O1SMODE="EXP", O2=0.42, O2TAB="FD SINE", O2POS=0.25, O2SEMI=0, O2DEC=0.28, O2SMODE="FWD", O2SCAN=0.8, TICK=0.32, TTYPE="PULSE", TTONE=0.48, TDEC=0.20, FTYPE="LPF", FCUT=0.62, FRES=0.25, FENV=0.78, FDEC=0.28)),
   V("SNARE", table="FD DUAL", pos=0.35, scan=0.55, sweep=0.06, wave=0.65, fm=0.35, note=53, drop=10, fall=0.02, body=0.35, decay=0.18, noise=0.72, ndec=0.18, color=3600, res=0.3, mode="BP", send=0.40, level=0.78, xy=0.7,
     vmod=[("O2 POS", 0.55)], pmod=[("F.RES", 0.55)], aspd=0.25,
     ex=dict(O1SMODE="BOUNCE", O2=0.45, O2TAB="MO VOWEL", O2POS=0.4, O2SEMI=7, O2DEC=0.26, NTYPE="PINK", FTYPE="BPF", FCUT=0.64, FRES=0.32, FENV=0.75, FDEC=0.30)),
   V("VOX", note=52, table="MO VOWEL", st="WT STAB", mac=[0.36, 0.28, 0.62, 0.34, 0.25, 0.58, 0.48, 0.38], adecp=0.52, send=0.50, level=0.60, xy=0.8,
     wtfree=1, aspd=0.40, pmod=[("MACRO 1", 0.75)],
     ex=dict(O2TAB="FORMANT", MDEL=0.18, MDEST="O1 POS", MAMT=0.72, MDEC=0.38, MLOOP=1.0, MDEST2="CUTOFF", MAMT2=0.66)),
   V("CHAT", table="METAL", pos=0.85, scan=-0.5, sweep=0.03, wave=0.82, oct=2, wdec=0.55, note=62, decay=0.07, noise=0.55, ndec=0.05, color=7400, mode="HP", choke=1, pan=0.2, send=0.20, level=0.78, xy=0.7,
     wtfree=1, vmod=[("CUTOFF", 0.45)],
     ex=dict(O1SMODE="RANDOM", O2=0.65, O2TAB="FX RING", O2SEMI=24, O2DEC=0.16, O2SMODE="RANDOM", O2SCAN=1.0, FTYPE="HPF", FCUT=0.62, FRES=0.35)),
   V("OHAT", table="METAL", pos=0.95, scan=-0.8, sweep=0.28, wave=0.75, oct=2, note=62, decay=0.55, noise=0.38, ndec=0.42, color=8000, mode="HP", choke=1, pan=-0.2, send=0.40, level=0.52, xy=0.7,
     wtfree=1, aspd=0.30, pmod=[("O2 POS", 0.70)],
     ex=dict(O1SMODE="TRI", O2=0.55, O2TAB="FX PHASE", O2SEMI=24, O2DEC=0.52, O2SMODE="TRI", O2SCAN=0.9, FTYPE="HPF", FCUT=0.70, FRES=0.38, FENV=0.36, FDEC=0.45)),
   V("BELL", note=62, table="HARMONIC", st="WT PLUCK", mac=[0.42, 0.35, 0.58, 0.28, 0.68, 0.58, 0.52, 0.32], adecp=0.58, pan=-0.35, send=0.55, level=0.60, xy=0.8,
     wtfree=1, vmod=[("MACRO 5", 0.50)], pmod=[("MACRO 2", 0.70)],
     ex=dict(O2TAB="MO BELL", MDEL=0.25, MDEST2="O1 POS", MAMT2=0.74, MDEC=0.50)),
   V("GRIT", note=56, table="GL SHUF", st="XMOD PERC", mac=[0.54, 0.56, 0.24, 0.38, 0.68, 0.42, 0.26, 0.42], pan=0.35, send=0.40, level=0.62, xy=0.9,
     wtfree=1, vmod=[("MACRO 2", 0.55)], ex=dict(O2TAB="SH CHEBY5")),
   V("MORPH", note=48, table="MO SYNC", st="POLY CHORD", mac=[0.42, 0.42, 0.62, 0.26, 0.06, 0.48, 0.38, 0.55], adecp=0.66, send=0.62, level=0.52, xy=1.0,
     aspd=0.45, pmod=[("MACRO 3", 0.80)],
     ex=dict(O2TAB="FX FM3", MDEL=0.20, MDEST="O1 POS", MAMT=0.78, MATK=0.22, MDEC=0.45, MLOOP=1.0, MDEST2="CUTOFF", MAMT2=0.66))]),
 ("LATIN", [   # Organic Latin percussion rebuilt: physical MEMBRANE congas/bongos, SHAKER, TICK RIM timbale & clave, natural DRIFT
   V("KICK", note=33, st="KICK SUB", mac=[0.84, 0.28, 0.24, 0.48, 0.20, 0.38, 0.18, 0.14], adecp=0.46, send=0.08, level=0.82,
     drift=0.10, vmod=[("MACRO 6", 0.45)]),
   V("RIM", note=66, st="TICK RIM", mac=[0.30, 0.22, 0.70, 0.74, 0.58, 0.46, 0.32, 0.22], send=0.40, level=0.68,
     drift=0.12, vmod=[("MACRO 4", 0.50)], ex=dict(TICK=0.35, TTYPE="H.SAW", TTONE=0.72, TDEC=0.16)),
   V("CLAP", note=48, st="CLAP BURST", mac=[0.46, 0.28, 0.54, 0.46, 0.38, 0.40, 0.18, 0.60], adec=0.48, send=0.48, level=0.74,
     drift=0.14, vmod=[("MACRO 8", 0.45)]),
   V("SHAKR", note=62, st="SHAKER", mac=[0.16, 0.68, 0.66, 0.64, 0.30, 0.52, 0.58, 0.80], choke=1, pan=0.25, send=0.25, level=0.76,
     drift=0.18, wtfree=1, vmod=[("MACRO 2", 0.40)]),
   V("GUIRO", note=66, st="SHAKER", mac=[0.32, 0.62, 0.56, 0.48, 0.38, 0.62, 0.42, 0.80], choke=1, pan=-0.25, send=0.35, level=0.72,
     drift=0.15, wtfree=1, ex=dict(TICK=0.42, TTYPE="BURST", TTONE=0.66, TDEC=0.24, FTYPE="BPF", FCUT=0.64, FRES=0.42)),
   V("CONGA", note=50, st="MEMBRANE", mac=[0.42, 0.48, 0.50, 0.40, 0.26, 0.18, 0.16, 0.30], adecp=0.56, pan=-0.35, send=0.32, level=0.76,
     drift=0.12, aspd=0.25, vmod=[("MACRO 4", 0.55)], pmod=[("MACRO 2", -0.50)]),
   V("BONGO", note=61, st="MEMBRANE", mac=[0.48, 0.38, 0.52, 0.42, 0.28, 0.16, 0.14, 0.32], adecp=0.42, pan=0.35, send=0.32, level=0.70,
     drift=0.12, vmod=[("MACRO 1", 0.50)]),
   V("CLAVE", note=74, st="TICK RIM", mac=[0.05, 0.16, 0.80, 0.82, 0.76, 0.62, 0.15, 0.26], pan=0.15, send=0.45, level=0.64,
     drift=0.08, vmod=[("MACRO 3", 0.35)])]),
 ("ELECTRO", [   # Futuristic Electro rebuilt: booming swept PUNCH KICK, snappy FM SNARE, metallic FM hats, sweeping FM TOM, FM COWBELL & ZAP
   V("KICK", note=29, st="PUNCH KICK", mac=[0.32, 0.76, 0.30, 0.25, 0.48, 0.52, 0.34, 0.58], curve=0.42, clip=0.25, send=0.05, level=0.86,
     vthrs=0.45, vmod=[("MACRO 2", 0.50)], ex=dict(TICK=0.34, TTYPE="PULSE", TTONE=0.52, TDEC=0.20)),
   V("SNARE", note=52, st="FM SNARE", mac=[0.44, 0.68, 0.12, 0.70, 0.68, 0.30, 0.56, 0.55], adec=0.28, send=0.42, level=0.78,
     vmod=[("MACRO 2", 0.55)]),
   V("CLAP", note=48, st="CLAP BURST", mac=[0.52, 0.24, 0.60, 0.50, 0.46, 0.48, 0.15, 0.68], adec=0.58, send=0.52, level=0.78,
     vmod=[("MACRO 8", 0.45)]),
   V("CHAT", note=64, st="FM HAT", mac=[0.64, 0.74, 0.14, 0.78, 0.34, 0.10, 0.42, 0.60], choke=1, pan=0.2, send=0.20, level=0.62,
     wtfree=1, vmod=[("MACRO 2", 0.45)]),
   V("OHAT", note=64, st="FM HAT", mac=[0.64, 0.74, 0.28, 0.76, 0.38, 0.48, 0.42, 0.60], choke=1, pan=-0.2, send=0.35, level=0.56,
     wtfree=1, aspd=0.30, pmod=[("MACRO 4", 0.55)]),
   V("TOM", note=40, st="FM TOM", mac=[0.42, 0.76, 0.34, 0.36, 0.22, 0.46, 0.56, 0.24], pan=-0.3, send=0.40, level=0.76,
     vmod=[("MACRO 2", 0.50)]),
   V("COWBL", note=60, st="FM COWBELL", mac=[0.56, 0.33, 0.82, 0.62, 0.58, 0.32, 0.30, 0.32], pan=0.3, send=0.40, level=0.58,
     vmod=[("MACRO 3", 0.50)]),
   V("ZAP", note=44, st="FM ZAP", mac=[0.74, 0.88, 0.0, 0.56, 0.48, 0.42, 0.32, 0.28], send=0.55, level=0.60,
     aspd=0.30, vmod=[("MACRO 2", 0.50)], pmod=[("MACRO 6", 0.75)])]),
 ("METAL", [   # Industrial Metal rebuilt: wavefolded FM kick w/ CLICK tick, IND HIT snare & clang, RING RIDE hats, XMOD TOM, anvil & noise
   V("KICK", note=31, table="FD DUAL", st="KICK FM", mac=[0.46, 0.34, 0.52, 0.26, 0.24, 0.24, 0.38, 0.58], adecp=0.54, clip=0.42, send=0.08, level=0.84,
     vthrs=0.40, vmod=[("MACRO 3", 0.55)], ex=dict(TICK=0.45, TTYPE="CLICK", TTONE=0.74, TDEC=0.16)),
   V("SNARE", note=50, table="METAL", st="IND HIT", mac=[0.66, 0.58, 0.76, 0.66, 0.48, 0.64, 0.36, 0.45], clip=0.28, send=0.45, level=0.72,
     vmod=[("MACRO 1", 0.55)], ex=dict(TICK=0.38, TTYPE="BURST", TTONE=0.62, TDEC=0.20)),
   V("CLANG", note=58, table="METAL", st="IND HIT", mac=[0.58, 0.68, 0.84, 0.72, 0.52, 0.52, 0.54, 0.72], pan=0.3, send=0.60, level=0.58,
     wtfree=1, aspd=0.30, pmod=[("MACRO 2", 0.70)]),
   V("CHAT", note=64, st="RING RIDE", mac=[0.80, 0.76, 0.78, 0.48, 0.24, 0.12, 0.42, 0.62], crush=0.32, choke=1, pan=0.2, send=0.20, level=0.56,
     wtfree=1, vmod=[("MACRO 1", 0.45)]),
   V("OHAT", note=64, st="RING RIDE", mac=[0.80, 0.74, 0.76, 0.56, 0.28, 0.44, 0.48, 0.68], crush=0.32, choke=1, pan=-0.2, send=0.35, level=0.50,
     wtfree=1, aspd=0.35, pmod=[("MACRO 4", 0.70)]),
   V("TOM", note=41, table="FD WRAP", st="XMOD TOM", mac=[0.38, 0.62, 0.56, 0.24, 0.62, 0.42, 0.46, 0.42], pan=-0.3, send=0.40, level=0.74,
     vmod=[("MACRO 2", 0.55)]),
   V("ANVIL", note=66, table="HARMONIC", st="RING RIM", mac=[0.68, 0.76, 0.65, 0.82, 0.46, 0.35, 0.65, 0.48], pan=-0.35, send=0.50, level=0.62,
     vmod=[("MACRO 2", 0.50)]),
   V("NOISE", note=42, table="GL NOISE", st="NOISE RISER", mac=[0.20, 0.88, 0.46, 0.72, 0.62, 0.55, 0.50, 0.0], adecp=0.54, crush=0.35, send=0.50, level=0.56,
     aspd=0.35, pmod=[("MACRO 5", 0.70)], ex=dict(O2TAB="SH HARD"))]),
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
 ("CYBER", [   # Dual-osc cyberpunk kit: scan modes, WTFREE hats/glitch, coloured noise, Tick shapes, 4D vel/pressure & dual Mod Env
   V("KICK", note=31, body=1.0, decay=0.55, click=0.2, drive=0.35, send=0.04, level=0.82,
     vthrs=0.45, vmod=[("O2 LVL", 0.50)],
     ex=dict(O2=0.55, O2TAB="FX FM2", O2POS=0.5, O2SEMI=12, O2DEC=0.25, O2SMODE="EXP", O2SCAN=0.0, O2STIME=0.35, MDEST="PITCH", MAMT=0.82, MDEC=0.32, TICK=0.5, TTYPE="PULSE", TTONE=0.7, TDEC=0.26)),
   V("SNARE", body=0.6, note=52, decay=0.14, noise=1.0, ndec=0.25, color=3000, mode="HP", send=0.32, level=0.8,
     vmod=[("CUTOFF", 0.45)],
     ex=dict(NTYPE="PINK", O2=0.5, O2TAB="FD DUAL", O2POS=0.3, O2SEMI=7, O2DEC=0.3, FTYPE="BPF", FCUT=0.62, FRES=0.35, FENV=0.75, FDEC=0.35, TICK=0.42, TTYPE="CLICK", TTONE=0.72, TDEC=0.16)),
   V("CLAP", noise=1.0, ndec=0.3, color=1100, res=0.45, mode="BP", burst=3, send=0.5, level=0.8,
     ex=dict(NTYPE="RES", FTYPE="HPF", FCUT=0.42, FRES=0.3)),
   V("CHAT", choke=1, pan=0.15, send=0.15, level=0.72, note=70, wtfree=1, vmod=[("CUTOFF", 0.40)],
     ex=dict(O2=1.0, O2TAB="DT PWM", O2POS=0.4, O2SEMI=24, O2DEC=0.14, O2FM=0.7, O2SMODE="RANDOM", O2SCAN=1.0, O2STIME=0.15, FTYPE="HPF", FCUT=0.70, FRES=0.4)),
   V("OHAT", choke=1, pan=-0.15, send=0.3, level=0.60, note=70, wtfree=1, aspd=0.30, pmod=[("F.RES", 0.55)],
     ex=dict(O2=1.0, O2TAB="DT PWM", O2POS=0.4, O2SEMI=24, O2DEC=0.6, O2FM=0.7, O2SMODE="RANDOM", O2SCAN=1.0, O2STIME=0.15, FTYPE="HPF", FCUT=0.70, FRES=0.45, FENV=0.35, FDEC=0.5)),
   V("TOM", table="BASIC", wave=0.9, pos=0.0, wdec=0.4, note=43, drop=5, fall=0.06, decay=0.3, pan=-0.3, send=0.3, level=0.72,
     vmod=[("F.RES", 0.45)],
     ex=dict(O1SMODE="BOUNCE", O2=0.4, O2TAB="SH CHEBY3", O2SEMI=-12, O2DEC=0.4, FTYPE="LPF", FCUT=0.55, FRES=0.6, FENV=0.85, FDEC=0.4)),
   V("GLTCH", table="GRIT", wave=0.0, note=60, decay=0.12, pan=0.3, send=0.4, level=0.64, wtfree=1, vmod=[("O2 POS", 0.55)],
     ex=dict(O2=0.9, O2TAB="GL SHUF", O2POS=0.0, O2SCAN=1.0, O2SMODE="STEP 8", O2STIME=0.25, O2DEC=0.35, FTYPE="PEQ", FCUT=0.7, FGAIN=0.85, FRES=0.6, MDEST="O2 PITCH", MAMT=0.3, MDEC=0.4)),
   V("ZAP", note=72, body=0.8, decay=0.3, send=0.45, level=0.6, pan=-0.2, aspd=0.35, pmod=[("CUTOFF", 0.70)],
     ex=dict(O2=0.7, O2TAB="MO SYNC", O2SMODE="SINE", O2SCAN=1.0, O2STIME=0.55, O2DEC=0.6, MDEST="PITCH", MAMT=0.15, MDEC=0.45, MDEL=0.16, MDEST2="O2 POS", MAMT2=0.78, FTYPE="LPF", FCUT=0.4, FRES=0.75, FENV=1.0, FDEC=0.45))]),
 ("SQLCH", syrkit("808", extra=((6, "TOM"), (8, "COWBL"), (9, "CYMB")))[:7] + [B303("SQLCH")]),
 ("BOOM", [   # Heavy Sound Structures: punch kick w/ PULSE tick & V.THRS, wire snare w/ BURST tick, WTFREE FM hats, sliding 808 w/ A.SPD
   V("KICK", note=33, st="PUNCH KICK", mac=[0.22, 0.62, 0.3, 0.15, 0.5, 0.45, 0.35, 0.45], curve=0.35, clip=0.25, send=0.03, level=0.8, vel=0.5,
     vthrs=0.45, vmod=[("MACRO 4", 0.55)], ex=dict(TICK=0.30, TTYPE="PULSE", TTONE=0.46, TDEC=0.18)),
   V("SNARE", note=50, st="WIRE SNARE", mac=[0.45, 0.3, 0.75, 0.35, 0.55, 0.45, 0.3, 0.2], adec=0.3, clip=0.15, send=0.3, level=0.8,
     vmod=[("MACRO 3", 0.45)], ex=dict(TICK=0.32, TTYPE="BURST", TTONE=0.64, TDEC=0.16)),
   V("CLAP", note=48, st="CLAP BURST", mac=[0.5, 0.25, 0.55, 0.5, 0.45, 0.45, 0.1, 0.6], adec=0.8, send=0.45, level=0.8, vmod=[("MACRO 8", 0.45)]),
   V("CHAT", note=62, st="FM HAT", mac=[0.62, 0.7, 0.15, 0.75, 0.35, 0.1, 0.4, 0.6], choke=1, pan=0.15, send=0.12, level=0.6, wtfree=1, vmod=[("CUTOFF", 0.35)]),
   V("OHAT", note=62, st="FM HAT", mac=[0.62, 0.7, 0.3, 0.72, 0.4, 0.55, 0.4, 0.6], choke=1, pan=-0.15, send=0.25, level=0.55, wtfree=1, aspd=0.30, pmod=[("MACRO 4", 0.55)]),
   V("TOM", note=43, st="FM TOM", mac=[0.45, 0.5, 0.25, 0.3, 0.15, 0.4, 0.5, 0.2], pan=-0.25, send=0.3, level=0.72, vmod=[("MACRO 2", 0.45)]),
   V("PERC", note=60, st="TICK RIM", mac=[0.25, 0.2, 0.6, 0.65, 0.6, 0.4, 0.3, 0.38], pan=0.3, send=0.35, level=0.7, aspd=0.25, pmod=[("MACRO 4", 0.8)]),
   V("808", note=36, st="808 SUB", mac=[0.65, 0.3, 0.35, 0.15, 0.2, 0.4, 0.55, 0.25], curve=0.5, clip=0.3, send=0.05, level=0.75, vel=0.4,
     vthrs=0.50, aspd=0.35, vmod=[("MACRO 3", 0.55)], pmod=[("MACRO 7", 0.65)])]),
 ("XMOD", [   # FM and ring: 808 kick w/ H.SAW tick, FM snare, room clap, WTFREE ring ride, delayed-shimmer chime, cowbell, Karplus string, zap
   V("KICK", note=33, st="KICK 808", mac=[0.28, 0.42, 0.45, 0.35, 0.0, 0.25, 0.45, 0.04], adecp=0.72, send=0.05, level=0.8,
     vthrs=0.45, vmod=[("MACRO 3", 0.50)], ex=dict(TICK=0.28, TTYPE="H.SAW", TTONE=0.52, TDEC=0.18)),
   V("SNARE", note=55, st="FM SNARE", mac=[0.45, 0.65, 0.1, 0.65, 0.65, 0.3, 0.55, 0.5], adec=0.3, send=0.35, level=0.78, vmod=[("MACRO 2", 0.50)]),
   V("CLAP", note=48, st="CLAP ROOM", mac=[0.57, 0.4, 0.5, 0.5, 0.3, 0.45, 0.45, 0.0], adec=0.6, send=0.4, level=0.78, vmod=[("MACRO 7", 0.45)]),
   V("RIDE", note=60, st="RING RIDE", mac=[0.75, 0.68, 0.7, 0.45, 0.3, 0.5, 0.25, 0.5], choke=1, pan=0.2, send=0.2, level=0.5, wtfree=1, aspd=0.35, pmod=[("MACRO 4", 0.65)]),
   V("CHIME", note=64, st="FM CHIME", mac=[0.55, 0.71, 0.55, 0.6, 0.15, 0.35, 0.65, 0.65], pan=-0.2, send=0.4, level=0.55,
     aspd=0.40, pmod=[("MACRO 4", 0.65)], ex=dict(MDEL=0.30, MDEST2="MACRO 8", MAMT2=0.76, MDEC=0.55)),
   V("COWBL", note=60, st="FM COWBELL", mac=[0.55, 0.33, 0.8, 0.6, 0.55, 0.35, 0.25, 0.3], pan=0.3, send=0.3, level=0.55, vmod=[("MACRO 3", 0.45)]),
   V("STRNG", note=48, st="STRING", mac=[0.75, 0.4, 0.3, 0.3, 0.6, 0.3, 0.1, 0.0], adecp=0.8, pan=-0.3, send=0.4, level=0.7,
     aspd=0.30, vmod=[("MACRO 5", 0.50)], pmod=[("MACRO 2", -0.50)]),
   V("ZAP", note=40, st="FM ZAP", mac=[0.7, 0.85, 0.0, 0.5, 0.4, 0.35, 0.25, 0.2], send=0.5, level=0.6, aspd=0.25, pmod=[("MACRO 6", 0.70)])]),
 ("IND", [   # Industrial rebuilt: sub kick w/ CLICK tick & V.THRS, res snare, WTFREE ind hit & shaker, ring rim, xmod tom/perc, morphing chords
   V("KICK", note=31, st="KICK SUB", mac=[0.9, 0.3, 0.3, 0.6, 0.25, 0.5, 0.3, 0.2], adecp=0.62, send=0.04, level=0.82,
     vthrs=0.45, vmod=[("MACRO 8", 0.55)], ex=dict(TICK=0.38, TTYPE="CLICK", TTONE=0.72, TDEC=0.14)),
   V("SNARE", note=52, st="SNARE RES", mac=[0.4, 0.6, 0.7, 0.5, 0.4, 0.65, 0.3, 0.2], adecp=0.5, send=0.35, level=0.75, vmod=[("MACRO 2", 0.50)]),
   V("HIT", note=50, st="IND HIT", mac=[0.65, 0.6, 0.8, 0.65, 0.5, 0.6, 0.4, 0.5], send=0.4, level=0.62, wtfree=1, aspd=0.30, vmod=[("MACRO 1", 0.55)], pmod=[("MACRO 2", 0.65)]),
   V("SHAKR", note=60, st="SHAKER", mac=[0.15, 0.75, 0.7, 0.6, 0.25, 0.5, 0.6, 0.75], choke=1, send=0.15, level=0.6, wtfree=1, vmod=[("MACRO 2", 0.40)]),
   V("RIM", note=60, st="RING RIM", mac=[0.65, 0.55, 0.7, 0.75, 0.35, 0.3, 0.6, 0.35], pan=0.25, send=0.3, level=0.6, vmod=[("MACRO 2", 0.45)]),
   V("TOM", note=41, st="XMOD TOM", mac=[0.35, 0.45, 0.5, 0.2, 0.6, 0.35, 0.45, 0.3], pan=-0.25, send=0.3, level=0.72, vmod=[("MACRO 2", 0.50)]),
   V("PERC", note=55, st="XMOD PERC", mac=[0.55, 0.5, 0.2, 0.4, 0.65, 0.4, 0.25, 0.4], pan=0.3, send=0.35, level=0.62, wtfree=1),
   V("CHORD", note=48, st="POLY CHORD", mac=[0.45, 0.35, 0.6, 0.15, 0.05, 0.4, 0.25, 0.5], adecp=0.72, send=0.35, level=0.55, bus=2,
     aspd=0.45, vmod=[("MACRO 3", 0.45)], pmod=[("MACRO 3", 0.75)],
     ex=dict(MDEL=0.24, MDEST="O1 POS", MAMT=0.72, MDEC=0.48, MLOOP=1.0, MDEST2="CUTOFF", MAMT2=0.64))]),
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
 beat("HOUSE", 124, 0.14, ["x...x...x...x..?", "...........g....", "....X.......X...", "o.o2.oo.o.oo.o?.", "..x...x...x...x.", "...........o..o.", "...o..?.g...o.", "x.....o...x...o."],
      lens=[16, 16, 16, 16, 16, 16, 14, 16], notes={5: ". . . . . . . . . . . 0 . . -2 .", 7: "0 . . . . . 3 . . . 5 . . . 3s ."}),
 beat("BOOM BAP", 90, 0.42, ["x......xX.....x.", "....X..g....X..?", "............g...", "x.o.x.o.x.o2x.o.", "..............o.", "...........g..o.", "...g..?.g...g...", "x.....o...x....."],
      notes={7: "0 . . . . . -2 . . . 3 . . . . ."}),
 beat("TRAP", 140, 0.0, ["x......x..x....?", "........X......g", "........x.......", "x.x.2.x.3.x.x32.", "..............o.", "x.........x..x..", "......o....?....", "x..o..x...o.x..o"],
      notes={0: "0 . . . . . . 0 . . 3 . . . . -2", 7: "0 . . 3 . . 7 . . . 5 . 3 . . 0s"}),
 beat("ELECTRO", 118, 0.06, ["x......x..x.....", "....X......gX...", "....x.......x..?", "x.xxx.2xx.xxx.3x", "..............o.", "......x....x..o.", "..x.....x.x..?", "x..x..o.x..x..o."],
      lens=[16, 16, 16, 16, 16, 16, 14, 16], notes={5: ". . . . . . 5 . . . . 0 . . -5 .", 7: "0 . . 12s . . 7 . 0 . . 10s . . 5 ."}),
 beat("FUNK", 100, 0.20, ["x.x...x...x..x..", "....X..g.g..X..g", "............o...", "x.o.x.2.x.o.x.o.", "......x........?", "...........o..g.", ".o....?o.....o..", "x..o..x...o...x."],
      notes={7: "0 . . 0 . . 3 . . . 5 . . . 7s ."}),
 beat("BREAK", 96, 0.14, ["x.x.......xx...?", "....X..g.g..X.2g", "................", "x.o.x.o.x.2.x.o.", ".............x..", "...........o....", "..g....?..g.....", "x.....o.....x..."],
      notes={7: "0 . . . . . -2 . . . . . 3 . . ."}),
 beat("DNB", 174, 0.0, ["x.........x....?", "....X..g....X..g", "................", "x.o.x.2.x.o.x.3.", "......o........?", "..............o.", "g..og.g.g..og.g.", "x.........x...o."],
      notes={7: "0 . . . . . . . . . 3 . . . -2s ."}),
 beat("JUNGLE", 165, 0.06, ["x.x.......x..x..", "....X..g.gx.X.2g", "........?.......", "x.xox.2ox.xox.3o", "..............o.", "...........o..g.", "....g.....?.....", "x.....o...x....."],
      notes={7: "0 . . . . . 5 . . . 3 . . . . ."}),
 beat("DEMBOW", 96, 0.0, ["x...x...x...x...", "...X..x....X..x.", "............o..?", "x.o.x.2.x.o.x.o.", "..............o.", "......o....?..o.", "..o...o...o...2.", "x..o..x...o..x.."],
      notes={5: ". . . . . . 0 . . . . . . . -5 .", 7: "0 . . 0 . . 3 . . . 5 . . 3 . ."}),
 beat("HALF TIME", 140, 0.0, ["x.........x....?", "........X......g", "........x.......", "x..ox..2x..ox..?", "..x.......x.....", ".............x2x", "......?.....g...", "x.......o...x..."],
      notes={7: "0 . . . . . . . -2 . . . 3s . . ."}),
 beat("TECHNO", 130, 0.0, ["x...x...x...x...", "................", "....x.......x..?", "..x.o.x...x.2.x.", "......o.......o.", "x....x..o.", "x..x.?.x..x.", "x..o..x...o..x.."],
      lens=[16, 16, 16, 16, 16, 10, 12, 16], notes={5: "0 . . . . 3 . . -2 .", 7: "0 . . 0 . . 1 . . . 0 . . 7s . ."}),
 beat("LOFI", 82, 0.50, ["x.......x.x....?", "....X..g....X...", "............g...", "x.o.x.o.x.o.x.2o", "..............?.", "...........g....", "......g....?g...", "x.....o...x...o."],
      notes={7: "0 . . . . . 5 . . . 3 . . . -2 ."}),
 beat("2-STEP", 132, 0.30, ["x......x..x.....", "....X..g....X..?", "....o.......o..g", "..x.2.x...x.o.x.", "......o........?", "..............o.", ".o....o..g..o.", "x..o....x...o..."],
      lens=[16, 16, 16, 16, 16, 16, 14, 16], notes={7: "0 . . 3 . . . . 5 . . . 3s . . ."}),
 beat("MOTORIK", 120, 0.0, ["x.x...x.x.x...x.", "....X.......X..g", "................", "x.o.x.o.x.o.x.2o", "......o.......o.", "...........o..", "....o..?....o...", "x.o.x.o.x.o.x.o."],
      lens=[16, 16, 16, 16, 16, 14, 16, 16], notes={7: "0 . 0 . 0 . 0 . 5 . 5 . 3 . -2 ."}),
 beat("BOSSA", 118, 0.10, ["x..xx..xx..xx..x", "................", "......g.......?.", "x.o.x.o.x.o.x.2o", "..............o.", "....o.....o.", "x..x..x...x..x..", "x.....o...x...o."],
      lens=[16, 16, 16, 16, 16, 12, 16, 16], notes={5: ". . . . 0 . . . . . 5 .", 7: "0 . . . . . 4 . . . 7 . . . 5 ."}),
 beat("POLY", 110, 0.04, ["x...x...x...x...", "....X......?X...", "......o.....", "x..x.2x...x..x..", "........o.....?.", "x..o..x..o..", "x.o.x.?", "x..o."],
      lens=[16, 16, 12, 16, 16, 12, 7, 5], notes={5: "0 . . 5 . . 7 . . 3 . .", 7: "0 . . 7 ."}),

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
