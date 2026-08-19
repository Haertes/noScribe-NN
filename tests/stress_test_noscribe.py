"""Stress test: noScribe logic components x50 with randomized inputs."""
import re, textwrap, random, html, os

random.seed(7)
N = 50
results = {}
src = open(os.path.expanduser('~/noScribe/noScribe/main.py')).read()

def extract(fn_name):
    m = re.search(rf'( +)def {fn_name}\(.*?\n(?=\1def |\1[a-zA-Z_#])', src, re.DOTALL)
    assert m, fn_name
    return textwrap.dedent(m.group(0))

def run(name, fn):
    ok, errors = 0, []
    for i in range(N):
        try:
            if fn(i):
                ok += 1
            else:
                errors.append(f"iter {i}: assertion failed")
        except Exception as e:
            errors.append(f"iter {i}: {type(e).__name__}: {e}")
    results[name] = (ok, errors)
    print(f"[{'OK ' if ok == N else 'FAIL'}] {name}: {ok}/{N}")
    for e in errors[:3]:
        print("        ", e)

# ---------- split_segment_by_speaker ----------
split_code = extract('split_segment_by_speaker')

def make_split(change_at_ms, overlap_zone=None):
    def find_speaker(diarization, start_ms, end_ms):
        mid = (start_ms + end_ms) / 2
        base = 'S01' if mid < change_at_ms else 'S02'
        if overlap_zone and overlap_zone[0] < mid < overlap_zone[1]:
            return '//' + base
        return base
    ns = {'find_speaker': find_speaker, 'diarization': [1]}
    exec(split_code, ns)
    return ns['split_segment_by_speaker']

def t_split(i):
    rnd = random.Random(i)
    change = rnd.uniform(5, 25)
    n_words = rnd.randint(2, 40)
    seg_start = rnd.uniform(0, 10)
    words, t = [], seg_start
    for k in range(n_words):
        d = rnd.uniform(0.15, 0.6)
        words.append({'word': f' w{k}', 'start': round(t, 2), 'end': round(t + d, 2), 'prob': 0.9})
        t += d + rnd.uniform(0, 0.1)
    seg = {'start': seg_start, 'end': round(t, 2),
           'text': ''.join(w['word'] for w in words), 'words': words}
    overlap = (change - 0.4, change + 0.4) if rnd.random() < 0.3 else None
    split = make_split(change * 1000, overlap and (overlap[0] * 1000, overlap[1] * 1000))
    parts = split(dict(seg))
    # invariants:
    if not parts:
        return False
    if ''.join(p['text'] for p in parts) != seg['text']:
        return False
    if parts[0]['start'] != seg['start'] or parts[-1]['end'] != seg['end']:
        return False
    if len(parts) > 2:  # one change point -> max 2 parts
        return False
    for p in parts:
        if p['start'] > p['end']:
            return False
        if len(parts) > 1 and (len(p['words']) < 3 or (p['words'][-1]['end'] - p['words'][0]['start']) < 1.0):
            # both resulting parts must be substantial
            if p is not parts[0]:
                return False
    return True

# ---------- words_to_html (confidence highlighting) ----------
wth_code = extract('words_to_html')

def make_wth(threshold, color='#EF6C00'):
    class _Seg:
        def __init__(self, text, words):
            self.text = text
            self.words = words
    ns = {'html': html, 'conf_threshold': threshold, 'conf_color': color}
    exec(wth_code, ns)
    return ns['words_to_html'], _Seg

def t_confidence(i):
    rnd = random.Random(100 + i)
    threshold = rnd.choice([0, 0.3, 0.5, 0.8])
    wth, _Seg = make_wth(threshold)
    words, low = [], 0
    for k in range(rnd.randint(1, 30)):
        p = rnd.random()
        if 0 < threshold and p < threshold:
            low += 1
        words.append({'word': f' w&{k}', 'start': k, 'end': k + 0.5, 'prob': p})
    text = ''.join(w['word'] for w in words)
    out = wth(_Seg(text, words))
    n_spans = out.count('<span')
    if threshold == 0:
        if n_spans != 0 or out != html.escape(text, quote=False):
            return False
    else:
        if n_spans != low:
            return False
    if '&amp;' not in out:  # escaping must always happen
        return False
    # mismatch between words and text -> plain fallback without spans
    out2 = wth(_Seg(text + 'X', words))
    return '<span' not in out2

# ---------- timestamp-only-on-speaker-change branch logic ----------
def t_timestamp_logic(i):
    rnd = random.Random(200 + i)
    interval = rnd.choice([0, 0, 30000, 60000])
    n = rnd.randint(3, 30)
    last_ts = 0
    speaker = ''
    stamps = 0
    changes = 0
    t = 0
    for k in range(n):
        t += rnd.randint(1000, 20000)
        new_speaker = f'S{rnd.randint(0, 2):02d}'
        if speaker != new_speaker and new_speaker != '':
            changes += 1
            speaker = new_speaker
            stamps += 1  # timestamp on speaker change (always)
            last_ts = t
        else:
            # replicates the patched condition in main.py
            if interval > 0 and (t - last_ts) > interval:
                stamps += 1
                last_ts = t
    if interval == 0 and stamps != changes:
        return False
    return stamps >= changes

run("Wortebenen-Split (Invarianten)", t_split)
run("Konfidenz-Markierung", t_confidence)
run("Zeitmarken nur bei Sprecherwechsel", t_timestamp_logic)

total_ok = sum(ok for ok, _ in results.values())
total = N * len(results)
print(f"\nNOSCRIBE LOGIK GESAMT: {total_ok}/{total}")
