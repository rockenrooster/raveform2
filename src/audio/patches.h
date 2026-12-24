#pragma once
// The sound library: every instrument the songs use, made from the five methods of voice.h.
#include "audio/voice.h"

namespace rv::snd::lib {

inline Patch analog(Wave w, int uni, float det, float cut, float env, float res) {
    Patch p;
    p.wave = w, p.uni = uni, p.detune = det, p.cut = cut, p.envAmt = env, p.res = res;
    return p;
}

// ---- Basses ------------------------------------------------------------------------------------------------------------
inline Patch rollBass(float cut = 260, float env = 2.6f, float drive = 0.45f) {  // the running sixteenths under techno
    Patch p = analog(Wave::Saw, 2, 0.10f, cut, env, 0.26f);
    p.mix2 = 0.35f, p.wave2 = Wave::Square, p.semi2 = 0, p.spread = 0.1f;
    p.sub = 0.75f, p.drive = drive, p.track = 0.35f;
    p.a = 0.002f, p.d = 0.16f, p.s = 0.35f, p.r = 0.05f, p.fd = 0.11f, p.fs = 0.10f, p.fr = 0.05f;
    return p;
}
inline Patch subBass(float cut = 420) {
    Patch p = analog(Wave::Tri, 1, 0, cut, 1.0f, 0.1f);
    p.sub = 0.9f, p.a = 0.004f, p.d = 0.4f, p.s = 0.85f, p.r = 0.09f, p.drive = 0.25f, p.spread = 0;
    return p;
}
inline Patch organBass() {  // round, wooden, the bass of house
    Patch p;
    p.kind = Kind::Fm;
    p.ratio[0] = 1, p.ratio[1] = 2, p.ratio[2] = 1, p.ratio[3] = 3;
    p.level[1] = 0.26f, p.level[2] = 0.20f, p.level[3] = 0.07f;
    p.dec[1] = 0.11f, p.dec[2] = 0.35f, p.dec[3] = 0.035f;
    p.a = 0.002f, p.d = 0.28f, p.s = 0.55f, p.r = 0.06f;
    return p;
}
inline Patch acid(float cut = 240, float res = 0.86f, float env = 3.4f) {
    Patch p = analog(Wave::Saw, 1, 0, cut, env, res);
    p.spread = 0, p.drive = 0.55f, p.glide = 0.045f, p.track = 0.3f;
    p.a = 0.001f, p.d = 0.2f, p.s = 0.55f, p.r = 0.04f, p.fd = 0.14f, p.fs = 0.05f;
    p.lfoBeats = 32, p.lfoCut = 0.9f;
    return p;
}
inline Patch reese(float cut = 520, float beats = 0) {  // detuned saws grinding against each other
    Patch p = analog(Wave::Saw, 4, 0.42f, cut, 0.8f, 0.18f);
    p.sub = 0.8f, p.spread = 0.45f, p.drive = 0.5f;
    p.a = 0.004f, p.d = 0.4f, p.s = 0.9f, p.r = 0.07f;
    p.lfoBeats = beats, p.lfoCut = beats > 0 ? 1.3f : 0;
    return p;
}
inline Patch wobble(float beats, float depth = 2.0f) {
    Patch p = analog(Wave::Saw, 3, 0.25f, 430, 0.3f, 0.46f);
    p.mix2 = 0.45f, p.wave2 = Wave::Square, p.semi2 = 0;
    p.sub = 0.9f, p.drive = 0.8f, p.spread = 0.3f, p.lfoBeats = beats, p.lfoCut = depth;
    p.a = 0.003f, p.d = 0.3f, p.s = 1, p.r = 0.06f;
    return p;
}
inline Patch growl() {
    Patch p;
    p.kind = Kind::Fm;
    p.ratio[0] = 1, p.ratio[1] = 1, p.ratio[2] = 2, p.ratio[3] = 1;
    p.level[1] = 0.55f, p.level[2] = 0.36f, p.level[3] = 0.25f, p.feedback = 0.45f;
    p.dec[1] = 0.5f, p.dec[2] = 0.22f, p.dec[3] = 0.16f;
    p.a = 0.003f, p.d = 0.4f, p.s = 0.8f, p.r = 0.05f;
    return p;
}
inline Patch slapBass() {  // disco
    Patch p;
    p.kind = Kind::String;
    p.ring = 1.6f, p.bright = 0.46f, p.damp = 0.35f, p.pick = 0.26f;
    p.a = 0.001f, p.d = 3, p.s = 1, p.r = 0.05f, p.gain = 0.9f;
    return p;
}

inline Patch roundBass(float cut = 300) {  // warm and plain: it carries, it does not growl
    Patch p = analog(Wave::Saw, 1, 0, cut, 1.5f, 0.06f);
    p.mix2 = 0.5f, p.wave2 = Wave::Tri, p.semi2 = 0, p.spread = 0;
    p.sub = 0.7f, p.drive = 0.08f, p.track = 0.4f;
    p.a = 0.004f, p.d = 0.24f, p.s = 0.5f, p.r = 0.07f, p.fd = 0.16f, p.fs = 0.22f, p.fr = 0.07f;
    return p;
}
inline Patch swayBass(float beats = 2, float cut = 260) {  // half-time records: a slow, soft opening and closing
    Patch p = roundBass(cut);
    p.uni = 2, p.detune = 0.10f, p.spread = 0.25f, p.lfoBeats = beats, p.lfoCut = 0.9f, p.s = 0.9f, p.r = 0.12f;
    return p;
}

// ---- Chords ---------------------------------------------------------------------------------------------------------------
inline Patch supersaw(float cut = 3800, float env = 1.2f) {
    Patch p = analog(Wave::Saw, 8, 0.34f, cut, env, 0.08f);
    p.spread = 0.95f, p.a = 0.006f, p.d = 0.5f, p.s = 0.75f, p.r = 0.22f, p.fd = 0.35f, p.fs = 0.45f, p.filt = Filt::Low12;
    return p;
}
inline Patch silk(float cut = 1700) {  // many saws with the light turned down
    Patch p = supersaw(cut * 1.60f, 1.0f);
    p.uni = 7, p.detune = 0.22f, p.res = 0.04f, p.a = 0.014f, p.s = 0.8f, p.r = 0.32f;
    return p;
}
inline Patch pad(float cut = 900, float attack = 0.7f) {
    Patch p = analog(Wave::Saw, 6, 0.18f, cut * 1.35f, 0.9f, 0.08f);
    p.spread = 1, p.a = attack, p.d = 1.5f, p.s = 0.85f, p.r = 1.6f, p.fa = attack * 1.6f, p.fd = 2, p.fs = 0.7f, p.fr = 1.5f;
    p.lfoHz = 0.13f, p.lfoCut = 0.35f;
    return p;
}
inline Patch glassPad() {
    Patch p;
    p.kind = Kind::Fm, p.par = true;
    p.ratio[0] = 1, p.ratio[1] = 2.003f, p.ratio[2] = 3.0f, p.ratio[3] = 5.01f;
    p.level[1] = 0.5f, p.level[2] = 0.10f, p.level[3] = 0.09f;
    p.dec[1] = 6, p.dec[2] = 4, p.dec[3] = 3;
    p.a = 0.6f, p.d = 2, p.s = 0.8f, p.r = 1.8f, p.lfoHz = 0.21f, p.lfoAmp = 0.15f;
    return p;
}
inline Patch strings(float cut = 2300) {
    Patch p = analog(Wave::Saw, 7, 0.17f, cut, 0.5f, 0.06f);
    p.spread = 0.9f, p.a = 0.16f, p.d = 1, p.s = 0.9f, p.r = 0.45f, p.fa = 0.25f, p.fs = 0.8f, p.filt = Filt::Low12;
    p.lfoHz = 5.1f, p.lfoPitch = 0.05f, p.lfoDelay = 0.4f;
    return p;
}
inline Patch stab(float cut = 1500, float env = 2.2f) {  // short, dark, made for echoes
    Patch p = analog(Wave::Saw, 4, 0.16f, cut, env, 0.22f);
    p.mix2 = 0.4f, p.wave2 = Wave::Square, p.semi2 = 0;
    p.a = 0.002f, p.d = 0.16f, p.s = 0.10f, p.r = 0.14f, p.fd = 0.12f, p.fs = 0.05f;
    return p;
}
inline Patch piano(float bright = 0.52f) {
    Patch p;
    p.kind = Kind::Modal, p.body = 5, p.ring = 3.6f, p.bright = bright, p.strike = 0.78f;
    p.a = 0.001f, p.d = 6, p.s = 1, p.r = 0.13f, p.gain = 0.8f;
    return p;
}
inline Patch rhodes() {
    Patch p;
    p.kind = Kind::Fm, p.par = true;
    p.ratio[0] = 1, p.ratio[1] = 1.002f, p.ratio[2] = 1, p.ratio[3] = 14;
    p.level[1] = 0.65f, p.level[2] = 0.17f, p.level[3] = 0.055f;
    p.dec[1] = 2.2f, p.dec[2] = 0.9f, p.dec[3] = 0.06f;
    p.a = 0.002f, p.d = 1.7f, p.s = 0.12f, p.r = 0.25f, p.lfoHz = 4.6f, p.lfoAmp = 0.12f;
    return p;
}
inline Patch clav() {
    Patch p;
    p.kind = Kind::String;
    p.ring = 0.9f, p.bright = 0.95f, p.damp = 0.10f, p.pick = 0.09f;
    p.a = 0.001f, p.d = 0.35f, p.s = 0.3f, p.r = 0.04f, p.gain = 0.9f;
    return p;
}
inline Patch brass(float cut = 1400) {
    Patch p = analog(Wave::Saw, 5, 0.14f, cut, 1.7f, 0.10f);
    p.spread = 0.6f, p.a = 0.028f, p.d = 0.35f, p.s = 0.75f, p.r = 0.12f, p.fa = 0.05f, p.fd = 0.3f, p.fs = 0.55f;
    p.pitchAmt = -0.6f, p.pitchTime = 0.06f;
    return p;
}
inline Patch choir(float vowel = 0, float to = 5) {
    Patch p;
    p.kind = Kind::Vox;
    p.vowel0 = vowel, p.vowel1 = to, p.vowelTime = 0.8f, p.breath = 0.07f, p.vib = 0.14f;
    p.a = 0.22f, p.d = 1, p.s = 0.9f, p.r = 0.7f, p.gain = 0.8f;
    return p;
}

// ---- Arpeggios and leads ---------------------------------------------------------------------------------------------------
inline Patch pluck(float cut = 700, float env = 3.2f, float dec = 0.14f) {
    Patch p = analog(Wave::Saw, 3, 0.11f, cut, env, 0.20f);
    p.spread = 0.7f, p.a = 0.001f, p.d = dec * 1.8f, p.s = 0, p.r = 0.12f, p.fd = dec, p.fs = 0;
    return p;
}
inline Patch singArp(float cut = 640, float env = 2.5f, float dec = 0.16f) {  // the running line: a pluck that sits inside the song
    Patch p = analog(Wave::Saw, 2, 0.07f, cut * 1.30f, env + 0.75f, 0.14f);
    p.sub = 0.18f, p.spread = 0.5f, p.a = 0.002f, p.d = dec * 2.1f, p.s = 0, p.r = 0.18f, p.fd = dec * 0.75f, p.fs = 0, p.track = 0.5f;
    return p;
}
// The ship's own, for side A: struck, bright for a moment, then singing. Every shot is one note of these.
inline Patch strike(float cut = 580, float env = 2.5f, float ring = 0.57f, int uni = 3, float det = 0.14f) {
    Patch p = analog(Wave::Saw, uni, det, cut, env, 0.60f);
    p.filt = Filt::Low12, p.mix2 = 0.17f, p.wave2 = Wave::Square, p.semi2 = -12, p.spread = uni > 4 ? 0.8f : 0.35f, p.track = 0.5f;
    p.a = 0.002f, p.d = ring, p.s = 0, p.r = 0.20f, p.fd = 0.38f, p.fs = 0, p.fr = 0.2f;
    return p;
}
inline Patch hollow(float cut = 600, float env = 2.4f, float ring = 0.52f) {  // a clarinet's shape, plucked
    Patch p = strike(cut, env, ring, 2, 0.06f);
    p.wave = Wave::Square, p.mix2 = 0.25f, p.wave2 = Wave::Tri, p.semi2 = 0;
    return p;
}
inline Patch mellow(float cut = 640, float env = 2.0f, float ring = 0.75f) {  // round and warm, with a longer tail
    Patch p = strike(cut, env, ring, 3, 0.12f);
    p.mix2 = 0.55f, p.wave2 = Wave::Tri, p.semi2 = 0, p.res = 0.35f, p.r = 0.28f;
    return p;
}
inline Patch warmLead(float cut = 1250) {  // it sings: slow to speak, slow to leave
    Patch p = analog(Wave::Saw, 3, 0.09f, cut * 1.70f, 1.5f, 0.08f);
    p.mix2 = 0.30f, p.wave2 = Wave::Tri, p.semi2 = 0;
    p.spread = 0.6f, p.a = 0.016f, p.d = 0.5f, p.s = 0.7f, p.r = 0.30f, p.fd = 0.4f, p.fs = 0.5f, p.glide = 0.03f, p.lfoHz = 5.1f, p.lfoPitch = 0.09f, p.lfoDelay = 0.28f, p.track = 0.4f;
    return p;
}
inline Patch toy(float cut = 1500) {  // the arcade, through a wooden door
    Patch p = analog(Wave::Square, 1, 0, cut * 1.25f, 1.3f, 0.06f);
    p.mix2 = 0.4f, p.wave2 = Wave::Tri, p.semi2 = 0, p.spread = 0, p.a = 0.002f, p.d = 0.20f, p.s = 0.12f, p.r = 0.10f, p.fd = 0.12f, p.fs = 0.2f, p.track = 0.5f;
    return p;
}
inline Patch softLead(float cut = 1300) {
    Patch p = analog(Wave::Saw, 5, 0.17f, cut, 1.6f, 0.14f);
    p.mix2 = 0.25f, p.wave2 = Wave::Square, p.semi2 = -12;
    p.spread = 0.75f, p.a = 0.008f, p.d = 0.35f, p.s = 0.55f, p.r = 0.22f, p.glide = 0.025f, p.lfoHz = 5.3f, p.lfoPitch = 0.10f, p.lfoDelay = 0.22f;
    return p;
}
inline Patch bigLead(float cut = 5200) {
    Patch p = analog(Wave::Saw, 8, 0.38f, cut, 0.7f, 0.06f);
    p.mix2 = 0.22f, p.wave2 = Wave::Saw, p.semi2 = 12, p.spread = 1, p.filt = Filt::Low12;
    p.a = 0.004f, p.d = 0.5f, p.s = 0.75f, p.r = 0.20f, p.glide = 0.02f, p.lfoHz = 5.6f, p.lfoPitch = 0.10f, p.lfoDelay = 0.2f;
    return p;
}
inline Patch squareLead(float pw = 0.5f, float cut = 3600) {
    Patch p = analog(Wave::Square, 1, 0, cut, 0.8f, 0.10f);
    p.pw = pw, p.spread = 0, p.a = 0.002f, p.d = 0.22f, p.s = 0.55f, p.r = 0.06f, p.lfoHz = 6, p.lfoPitch = 0.16f, p.lfoDelay = 0.16f;
    return p;
}
inline Patch chip(float pw = 0.25f) {
    Patch p = squareLead(pw, 7000);
    p.d = 0.10f, p.s = 0.12f, p.r = 0.03f, p.lfoPitch = 0;
    return p;
}
inline Patch hoover() {
    Patch p = analog(Wave::Saw, 6, 0.55f, 3000, 0.5f, 0.12f);
    p.mix2 = 0.5f, p.wave2 = Wave::Square, p.semi2 = -12, p.spread = 0.8f, p.drive = 0.35f;
    p.pitchAmt = -7, p.pitchTime = 0.11f, p.a = 0.004f, p.d = 0.5f, p.s = 0.8f, p.r = 0.15f, p.lfoHz = 5.8f, p.lfoPitch = 0.18f;
    return p;
}
inline Patch voxChop(float v0, float v1, float t = 0.05f) {
    Patch p;
    p.kind = Kind::Vox;
    p.vowel0 = v0, p.vowel1 = v1, p.vowelTime = t, p.breath = 0.12f, p.vib = 0.10f, p.size = 1.14f;
    p.a = 0.010f, p.d = 0.3f, p.s = 0.8f, p.r = 0.08f, p.gain = 0.9f;
    return p;
}
inline Patch bell(int body = 0, float ring = 2.2f, float bright = 0.5f) {  // 0 bell 1 marimba 2 plate 3 glass 4 steel pan
    Patch p;
    p.kind = Kind::Modal, p.body = body, p.ring = ring, p.bright = bright, p.strike = body == 1 ? 0.45f : 0.7f;
    p.a = 0.001f, p.d = 6, p.s = 1, p.r = 0.35f, p.gain = 0.8f;
    return p;
}
inline Patch harp(float ring = 2.6f, float bright = 0.6f) {
    Patch p;
    p.kind = Kind::String, p.ring = ring, p.bright = bright * 0.62f, p.damp = 0.30f, p.pick = 0.40f;  // gut, not steel
    p.a = 0.001f, p.d = 6, p.s = 1, p.r = 0.4f, p.gain = 0.9f;
    return p;
}
inline Patch fmPluck(float mod = 0.45f, float dec = 0.12f, float ratio = 2) {
    Patch p;
    p.kind = Kind::Fm;
    p.ratio[1] = ratio, p.ratio[2] = 1, p.ratio[3] = 5;
    p.level[1] = mod, p.level[2] = 0.18f, p.level[3] = 0.06f;
    p.dec[1] = dec, p.dec[2] = 0.3f, p.dec[3] = 0.03f;
    p.a = 0.001f, p.d = 0.32f, p.s = 0, p.r = 0.16f;
    return p;
}
inline Patch musicBox() {  // small steel teeth over a warm tone
    Patch p;
    p.kind = Kind::Fm;
    p.ratio[1] = 4, p.ratio[2] = 1, p.ratio[3] = 9;
    p.level[1] = 0.24f, p.level[2] = 0.10f, p.level[3] = 0.045f;
    p.dec[1] = 0.16f, p.dec[2] = 0.5f, p.dec[3] = 0.04f;
    p.a = 0.001f, p.d = 0.70f, p.s = 0, p.r = 0.30f;
    return p;
}
inline Patch flute() {
    Patch p = analog(Wave::Tri, 2, 0.05f, 2400, 0.6f, 0.05f);
    p.noise = 0.05f, p.spread = 0.3f, p.a = 0.05f, p.d = 0.3f, p.s = 0.85f, p.r = 0.14f, p.lfoHz = 4.9f, p.lfoPitch = 0.16f, p.lfoAmp = 0.1f, p.lfoDelay = 0.2f, p.glide = 0.03f;
    return p;
}
inline Patch air(float cut = 5000) {  // breath: a noise that sings a little
    Patch p = analog(Wave::Sine, 1, 0, cut, 0, 0.5f);
    p.noise = 0.9f, p.filt = Filt::Band, p.a = 0.8f, p.d = 1, p.s = 0.8f, p.r = 1.2f;
    return p;
}

}  // namespace rv::snd::lib
