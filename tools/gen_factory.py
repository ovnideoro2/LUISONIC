#!/usr/bin/env python3
"""Genera Source/Factory.h (presets y patches de fabrica) a partir del bloque FAC de Luisonic_FM-v7-7.html.

Uso:  python tools/gen_factory.py ruta/Luisonic_FM-v7-7.html  > Source/Factory.h
Los valores se convierten a las unidades de los parametros del plugin:
  wav (0..7) y mult (0..15) pasan de "normalizado" a entero, delay/tipo de distorsion a entero, etc.
"""
import json, sys

def load_fac(path):
    for line in open(path, encoding='utf-8').read().split('\n'):
        if line.startswith('const FAC='):
            s = line.index('{'); e = line.rindex('};') + 1
            return json.loads(line[s:e])
    raise SystemExit('no se encontro const FAC= en el HTML')

FXD = {
 'eq':   {'on':0,'b0':.5,'b1':.5,'b2':.5,'b3':.5,'b4':.5,'q':.4,'fr':.5},
 'comp': {'on':0,'ratio':3,'opto':0,'hp':0,'dist':0,'brit':0,'inp':.5,'att':.35,'rel':.5,'out':.62,'mix':1},
 'dist': {'on':0,'drive':.5,'type':.67,'bias':.2,'tone':.6,'lvl':.5,'mix':.6},
 'od':   {'on':0,'drive':.4,'tight':.4,'mid':.5,'tone':.5,'lvl':.5,'mix':1},
 'dly':  {'on':0,'div':.5,'fb':.4,'tone':.6,'ping':.7,'mod':.15,'rate':.3,'mix':.3},
 'rev':  {'on':0,'size':.5,'pre':.1,'damp':.5,'lo':.2,'wid':1,'mix':.3},
}
PFX = {'eq':'eq','comp':'cp','dist':'ds','od':'od','dly':'dl','rev':'rv'}
OPS_DEF = {'vol':.5,'wav':0,'mult':1/15,'tune':.5,'fall':0,'att':0,'dec':.3,'fbk':0}

def num(v):
    v = float(v)
    if abs(v - round(v)) < 1e-9: return str(int(round(v)))
    return ('%.5f' % v).rstrip('0').rstrip('.')

def conv(d):
    out = []
    ops = d.get('ops', [{}, {}])
    for tag, o in (('c', ops[0]), ('m', ops[1])):
        o = dict(OPS_DEF, **o)
        keys = ['vol','wav','fbk','mult','tune','fall','att','dec'] if tag == 'c' else ['vol','wav','mult','tune','fall','att','dec']
        for k in keys:
            v = o[k]
            if k == 'wav':  v = int(round(v * 7))
            if k == 'mult': v = int(round(v * 15))
            out.append('%s_%s=%s' % (tag, k, num(v)))
    n = dict({'vol':0,'tone':.5,'dec':.2}, **d.get('noise', {}))
    for k in ('vol','tone','dec'): out.append('n_%s=%s' % (k, num(n[k])))
    out.append('lvl=%s' % num(d.get('lvl', .8)))
    out.append('pan=%s' % num(d.get('pan', .5)))
    fx = d.get('fx', {})
    for name in ('eq','comp','dist','od','dly','rev'):
        p = dict(FXD[name], **fx.get(name, {}))
        for k in FXD[name]:
            v = p[k]
            if name == 'dist' and k == 'type': v = int(round(v * 3))
            if name == 'dly' and k == 'div':   v = int(round(v * 6))
            if name == 'comp' and k in ('ratio','dist','opto','hp','brit'): v = int(round(v))
            if k == 'on': v = 1 if v else 0
            out.append('fx_%s_%s=%s' % (PFX[name], k, num(v)))
    return ';'.join(out) + ';'

def seq_text(patterns):
    """mismo formato que Sequencer::serialize(): indice|pattern actual|(F/E + pattern)x16"""
    def put(p):
        s = ''
        for t in range(6):
            row = p[t] if p and t < len(p) else [0]*16
            s += ''.join('1' if (i < len(row) and row[i]) else '0' for i in range(16))
        return s + '|'
    cur = patterns.get(0)
    o = '0|' + put(cur)
    for i in range(16):
        pat = patterns.get(i)
        o += ('F' if pat else 'E') + put(pat)
    return o

def cstr(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'

def main():
    fac = load_fac(sys.argv[1])
    ps = {int(k): v for k, v in fac['PS'].items()}
    pats = {int(k): v['p'] for k, v in fac['PT'].items()}
    o = []
    o.append('// Luisonic FM - presets y patches de fabrica (GENERADO por tools/gen_factory.py desde Luisonic_FM-v7-7.html; no editar a mano)')
    o.append('#pragma once')
    o.append('#include "Library.h"')
    o.append('namespace lf {')
    o.append('struct FactoryPreset { const char* name; const char* data; };')
    o.append('struct FactoryPatch  { const char* name; const char* voice[6]; };')
    o.append('constexpr int FACTORY_PRESETS_PER_VOICE = 10;')
    o.append('inline const FactoryPreset FACTORY_PRESETS[6][10] = {')
    for k in range(6):
        o.append('  {')
        for i in range(10):
            p = ps[k][i]
            o.append('    { %s,\n      %s },' % (cstr(p['name']), cstr(conv(p['data']))))
        o.append('  },')
    o.append('};')
    pms = [x for x in fac['PM'] if x]
    o.append('constexpr int FACTORY_PATCH_COUNT = %d;' % len(pms))
    o.append('inline const FactoryPatch FACTORY_PATCHES[%d] = {' % len(pms))
    for x in pms:
        o.append('  { %s, {' % cstr(x['name']))
        for k in range(6):
            o.append('      %s,' % cstr(conv(ps[k][x['s'][k]]['data'])))
        o.append('  } },')
    o.append('};')
    o.append('// banco de patterns de fabrica (A1..C2 del HTML); lo comparten todos los patches de fabrica')
    o.append('inline const char* factorySeq() { return %s; }' % cstr(seq_text(pats)))
    o.append('''
// Rellena una biblioteca vacia con los presets (memorias 001-010 de cada instrumento) y patches (001-00N) de fabrica.
inline void seedFactory(Library& lib)
{
    for (int v = 0; v < 6; v++)
        for (int i = 0; i < FACTORY_PRESETS_PER_VOICE; i++) {
            PresetSlot& d = lib.preset[v][i];
            d.used = true; d.name = FACTORY_PRESETS[v][i].name; d.data = FACTORY_PRESETS[v][i].data;
        }
    for (int p = 0; p < FACTORY_PATCH_COUNT; p++) {
        PatchSlot& d = lib.patch[p];
        d.used = true; d.name = FACTORY_PATCHES[p].name;
        for (int v = 0; v < 6; v++) d.voice[v] = FACTORY_PATCHES[p].voice[v];
        d.seq = factorySeq();
    }
}
}''')
    print('\n'.join(o))

main()
