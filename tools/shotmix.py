# How far the notes of the shots stand in front of the band, song by song (scripts/shots-mix.ps1): the middle one, the weakest tenth, and how even they are.
#   python -I -B tools/shotmix.py folder [tune.inc]        with tune.inc: corrects it so that a strike is as loud
#   against the rest of the song everywhere (kStrike), and the middle one never less than kFront decibels in front where the melody lives
import sys, glob, os, re, importlib.util
spec = importlib.util.spec_from_file_location('who', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'who_sings.py')); who = importlib.util.module_from_spec(spec); spec.loader.exec_module(who)
kStrike = {'A': 0.0, 'B': 0.0, 'drop': -0.5}; kFront = 6.0  # (the first game, measured the same way: strikes -5.3 to -9.6 under much louder drums, front -3.4 to +2.0)
at = {}
print(f"{'':10s} front    low  phone   even strike    tune against the whole")
for f in sorted(glob.glob(os.path.join(sys.argv[1], '*.stems'))):
    m = who.play(f); name = os.path.basename(f)[:-6]; at[name] = m
    print(f"{name:10s} {m['front']:5.1f} {m['low']:6.1f} {m['phone']:6.1f} {m['even']:6.1f} {m['strike']:6.1f} {m['level']:10.1f}")
if len(sys.argv) > 2:
    t = open(sys.argv[2], encoding='utf-8').read(); head = t[:t.index('{\n') + 2]
    old = [[float(x) for x in r.split(',')] for r in re.findall(r'\{([-\d., ]+)\}', t)]
    for n in range(1, 11):
        for i, s in enumerate(('A', 'B', 'drop')):
            if f's{n:02d}_{s}' not in at: continue
            m = at[f's{n:02d}_{s}']; old[n][i] = min(max(old[n][i] + max(kStrike[s] - m['strike'], kFront - m['front']), -15.0), 15.0)
    old[0] = old[1]
    open(sys.argv[2], 'w', encoding='utf-8', newline='\n').write(head + ''.join('    {%.1f, %.1f, %.1f},\n' % tuple(r) for r in old) + '};\n')
    print('written; now rebuild')
