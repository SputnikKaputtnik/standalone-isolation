#!/usr/bin/env python3
"""Teaches the language model to pick MU-TH-UR's card:   python3 train_model.py <the model's folder, from Hugging Face> <out folder> [how many rounds: 4]

It is shown a question and the ten sentences of src/mother/cards.txt that fit best, and learns to say the letter of the right one, with a yes or no where that was asked for (" C", " C yes"),
or " N": none of them. src/mother/mind.cpp asks it in the same words, and finds the ten in the same way (Cards::near).

training.jsonl has the questions. Qwen2.5 7B wrote them, fourteen for each sentence, and those are left that led Qwen2.5 14B back to the same sentence among its twelve nearest; under
"card": null are those that no sentence answers. The cards' own questions (`?`) come on top. training_test.tsv is never trained on: 123 questions written by hand, and 200 of the cards' own.

With 0 rounds it only measures the model in the first folder. Needs torch, transformers and a graphics card with 12 GB; takes some ten minutes. After it comes pack_model.py."""
import json, math, os, random, re, shutil, sys, time
from collections import defaultdict
import torch
from safetensors import safe_open
from tokenizers import Tokenizer
from transformers import AutoModelForCausalLM

HERE = os.path.dirname(os.path.abspath(__file__))
LETTERS, MOST, BATCH, RATE = 'ABCDEFGHIJ', 10, 16, 3e-5
YES_OR_NO = re.compile(r"(is|isnt|isn't|are|was|were|do|does|did|can|could|has|have|had|will|would|should|am)\b")

# --- Words, as in mind.cpp: kSame and kAlike, kPlain, cut, bare, alike, slip.
SAME = dict(old='age', aged='age', born='birth', birthplace='birth', birthday='birth', job='role', occupation='role', find='found', discovered='found', discover='found', lost='missing',
    disappear='missing', vanish='missing', big='long', size='long', length='long', gun='weapon', buy='bought', dead='death', die='death', died='death', alive='death', arrive='estimated',
    arrival='estimated', eta='estimated', back='return', employer='employee', own='owner', owns='owner', owned='owner', smoke='smoking', fast='travel', speed='travel', paid='payment',
    pay='payment', vessel='ship', mom='mother', mum='mother', everybody='everyone', anybody='anyone', synthetics='synthetic', photo='picture', onboard='aboard', board='aboard')
PLAIN = set('a an the is are was were be been am do does did has have had of to in on at for with and or by from please there now me tell show give us it its this that these those would could will '
            'should can may about'.split())
def cut(w):
    for end in ('ing', 'ies', 'ed', 's'):
        if w.endswith(end) and len(w) - len(end) >= 4 and not w.endswith('ss'): return w[:-len(end)]
    return w
def bare(text):
    all_ = (w[:-2] if w.endswith("'s") else w.replace("'", '') for w in re.findall(r"[a-z0-9]+(?:['-][a-z0-9]+)*", text.lower()))
    return [w for w in dict.fromkeys(all_) if w not in PLAIN]
def alike(w): return cut(SAME.get(cut(w), cut(w)))
def alikes(text): return {alike(w) for w in bare(text)}
def slip(a, b): # one letter too many, too few, wrong, or two in the wrong order
    if abs(len(a) - len(b)) > 1: return False
    i = 0
    while i < min(len(a), len(b)) and a[i] == b[i]: i += 1
    return a[i:] == b[i + 1:] or a[i + 1:] == b[i:] or a[i + 1:] == b[i + 1:] or (a[i:i + 2] == b[i:i + 2][::-1] and a[i + 2:] == b[i + 2:])


def read_cards(path):
    """The sentences, each with the words of its topic and its questions: those that lead to it (`?`), and those that only help to find it (`~`)."""
    cards, keys, asked, more = [], [], [], []
    for line in open(path, encoding='utf8'):
        line = line.strip()
        if line.startswith('=='): keys = line.partition('|')[2].split(',')
        elif line.startswith('? '): asked += [q.strip().lower() for q in line[2:].split('/')]
        elif line.startswith('~ '): more += [q.strip().lower() for q in line[2:].split('/')]
        elif keys and (m := re.match(r'[SFHEW=]!? (.+)', line)):
            cards.append(dict(text=m[1], keys=set().union(*map(alikes, keys)), asked=[q for q in asked if '*' not in q], more=more))
            asked, more = [], []
    return cards


class Near:
    """Cards::near: how much of a question is in a sentence, in a question that is known for it and in its topic, rare words counting more; and how near the meanings of the words are."""
    def __init__(self, cards, folder, without):
        self.count = len(cards)
        embed = safe_open(os.path.join(folder, 'model.safetensors'), 'pt').get_tensor('model.embed_tokens.weight').float()
        self.embed, self.words, self.known = embed - embed.mean(0), Tokenizer.from_file(os.path.join(folder, 'tokenizer.json')), {}
        self.lines = [[c['text']] + [q for q in c['asked'] + c['more'] if q not in without] for c in cards]
        self.sets = [[alikes(t) for t in lines] for lines in self.lines]
        self.keys = [c['keys'] for c in cards]
        counts = defaultdict(int)
        for sets in self.sets:
            for w in set().union(*sets): counts[w] += 1
        self.rare = {w: math.log(1 + len(cards) / n) for w, n in counts.items()}
        for keys in self.keys:
            for w in keys: self.rare.setdefault(w, math.log(1 + len(cards) / 8))
        docs = [(n, w) for n, lines in enumerate(self.lines) for t in lines if (w := bare(t))]
        words = sorted({w for _, d in docs for w in d})
        at, longest = {w: i for i, w in enumerate(words)}, max(len(d) for _, d in docs)
        self.means = torch.stack([self.meaning(w) for w in words])
        self.which = torch.tensor([[at[w] for w in d] + [0] * (longest - len(d)) for _, d in docs])
        self.weigh = torch.tensor([[self.weight(w) for w in d] + [0.0] * (longest - len(d)) for _, d in docs])
        self.of, self.same = torch.tensor([n for n, _ in docs]), [frozenset(d) for _, d in docs]
    def weight(self, w): return self.rare.get(alike(w), 3.0)
    def meaning(self, w):
        if w not in self.known:
            x = self.embed[self.words.encode(' ' + w, add_special_tokens=False).ids].mean(0)
            self.known[w] = x / x.norm()
        return self.known[w]
    def __call__(self, question, itself=True): # itself: also by this very question, should the cards have it. (Not for training: it would learn to trust the first one.)
        k, words = set(), bare(question)
        for w in alikes(question):
            if w not in self.rare and len(w) >= 5: w = min((v for v in self.rare if len(v) >= 4 and slip(w, v)), key=self.rare.get, default=w)
            k.add(w)
        if not words: return []
        sum_ = lambda s: sum(self.rare.get(w, 3.0) for w in s)
        whole, by = sum_(k) or 1, torch.tensor([self.weight(w) for w in words])
        like = (torch.stack([self.meaning(w) for w in words]) @ self.means.T)[:, self.which].masked_fill((self.weigh == 0)[None], -1)
        m = (like.max(2).values * by[:, None]).sum(0) / by.sum() + 0.5 * (like.max(0).values * self.weigh).sum(1) / self.weigh.sum(1)
        if not itself: m = m.masked_fill(torch.tensor([s == frozenset(words) for s in self.same]), 0)
        points = torch.zeros(self.count).scatter_reduce(0, self.of, m, 'amax', include_self=True).tolist()
        for n, (text, *asked) in enumerate(self.sets):
            points[n] += 0.5 * sum_(k & text) / whole + sum_(k & self.keys[n]) / whole + max((sum_(k & q) / (sum_(k | q) or 1) for q in asked if itself or q != k), default=0)
        return [n for n in sorted(range(self.count), key=lambda n: -points[n])[:MOST] if points[n] > 0]


def main(folder, out, rounds):
    words = Tokenizer.from_file(os.path.join(folder, 'tokenizer.json'))
    numbers = lambda text: words.encode(text, add_special_tokens=False).ids
    end, none, letters, yes_no = 2, numbers(' N')[0], [numbers(' ' + x)[0] for x in LETTERS], dict(yes=numbers(' yes')[0], no=numbers(' no')[0])
    cards = read_cards(os.path.join(HERE, '../../src/mother/cards.txt'))
    prompt = lambda q, near: numbers('Question: %s\n%sQuestion: %s\nAnswer:' % (q, ''.join('%s %s\n' % (LETTERS[i], cards[n]['text']) for i, n in enumerate(near)), q))

    tests, own = [], set() # question, the right cards, yes or no, whether it is one of the cards' own
    for line in open(os.path.join(HERE, 'training_test.tsv'), encoding='utf8'):
        if line.startswith('#'): continue
        q, right, *is_ = line.rstrip('\n').split('|') if '|=' in line else re.match(r'([^|]*)\|(.*?)(?:\|([yn]?))?$', line.rstrip('\n')).groups(default='')
        if right.startswith('='): own.add(q)
        tests.append((q, set() if right == '0' else {n for n, c in enumerate(cards) if (c['text'] == right[1:] if right.startswith('=') else re.search(right, c['text']))},
                      {'y': 'yes', 'n': 'no'}.get(is_[0] if is_ else '', 'open'), right.startswith('=')))
    near = Near(cards, folder, own)

    def pad(rows): # (on the left: what is asked for stands at the end)
        longest = max(map(len, rows))
        x, there = (torch.tensor([[0] * (longest - len(r)) + (r if v is None else [v] * len(r)) for r in rows]).cuda() for v in (None, 1))
        return dict(input_ids=x, attention_mask=there, position_ids=(there.cumsum(1) - 1).clamp(0))

    def measure():
        model.eval()
        for name, part in (("the cards' own", [t[:3] for t in tests if t[3]]), ('by hand', [t[:3] for t in tests if not t[3]])):
            right = said_no = first = within = asked = polar = polar_right = 0
            for i in range(0, len(part), BATCH):
                these = [(q, wanted, is_, near(q)) for q, wanted, is_ in part[i:i + BATCH]]
                rows = [prompt(q, c) for q, _, _, c in these]
                with torch.no_grad(), torch.autocast('cuda', torch.bfloat16):
                    pick = model(**pad(rows), logits_to_keep=1).logits[:, -1].float()[:, letters + [none]].argmax(1).tolist()
                    rows = [r + [(letters + [none])[p]] for r, p in zip(rows, pick)]
                    then = model(**pad(rows), logits_to_keep=1).logits[:, -1].float()[:, [yes_no['yes'], yes_no['no'], end]].argmax(1).tolist()
                for (q, wanted, is_, c), p, t in zip(these, pick, then):
                    if not wanted: said_no += p >= len(c); continue
                    good = p < len(c) and c[p] in wanted
                    asked, right, first, within = asked + 1, right + good, first + (c[:1] != [] and c[0] in wanted), within + bool(wanted & set(c))
                    if good and is_ != 'open': polar, polar_right = polar + 1, polar_right + (('yes', 'no', 'open')[t] == is_)
            print('  %s: %d of %d right (the first of the ten: %d, any of them: %d)' % (name, right, asked, first, within) +
                  ('; %d of %d declined that have no answer; yes or no right in %d of %d' % (said_no, len(part) - asked, polar_right, polar) if len(part) > asked else ''), flush=True)
        model.train()

    model = AutoModelForCausalLM.from_pretrained(folder, dtype=torch.float32, attn_implementation='sdpa').cuda()
    if rounds:
        never = {frozenset(alikes(q)) for q, *_ in tests}
        ask = [(q, n, 'open') for n, c in enumerate(cards) for q in c['asked'] if q not in own and not YES_OR_NO.match(q)] * 2
        where = {c['text']: n for n, c in enumerate(cards)}
        for line in open(os.path.join(HERE, 'training.jsonl'), encoding='utf8'):
            d = json.loads(line)
            if d['card'] is None: ask += [(q, -1, 'open') for q in d['open']] * 2
            elif d['card'] in where: ask += [(q, where[d['card']], is_) for is_ in ('open', 'yes', 'no') for q in d.get(is_, [])]
        ask = [a for a in ask if frozenset(alikes(a[0])) not in never]
        r, all_ = random.Random(5), []
        for q, n, is_ in ask:
            c, x = near(q, itself=False), r.random()
            if n >= 0 and n not in c: c = c[:MOST - 1] + [n]
            if n >= 0 and x < .06 and c.index(n) > 0: c, n = [i for i in c if i != n], -1 # (the right one is missing)
            elif n >= 0 and x > .7: r.shuffle(c)
            all_.append((q, c, n, is_))
        def mistyped(q):
            i, x = r.randrange(1, len(q) - 1), r.random()
            return q[:i] + (q[i + 1:] if x < .4 else q[i + 1] + q[i] + q[i + 2:] if x < .7 else r.choice('abcdefghijklmnopqrstuvwxyz') + q[i + 1:])
        steps, best, todo, loss, since = int(len(all_) * rounds / BATCH), torch.optim.AdamW(model.parameters(), lr=RATE, weight_decay=0.01, fused=True), [], 0, time.time()
        print('%d questions, %d of them without an answer, %d steps' % (len(all_), sum(a[2] < 0 for a in all_), steps), flush=True)
        for step in range(steps):
            if len(todo) < BATCH: todo += r.sample(all_, len(all_))
            these, todo, rows = todo[:BATCH], todo[BATCH:], []
            for q, c, n, is_ in these:
                if len(q) > 5 and r.random() < .15: q = mistyped(q)
                rows.append((prompt(q, c), ([none] if n < 0 else [letters[c.index(n)]] + ([yes_no[is_]] if is_ != 'open' else [])) + [end]))
            for g in best.param_groups: g['lr'] = RATE * min(1, (step + 1) / 50) * (0.05 + 0.475 * (1 + math.cos(math.pi * step / steps)))
            for half in (rows[:BATCH // 2], rows[BATCH // 2:]):
                wide = max(len(a) for _, a in half)
                wanted = torch.tensor([[-100] * (wide - len(a)) + a for _, a in half]).cuda()
                with torch.autocast('cuda', torch.bfloat16): says = model(**pad([p + a for p, a in half]), logits_to_keep=wide + 1, use_cache=False).logits[:, :-1].float()
                off = torch.nn.functional.cross_entropy(says.reshape(-1, says.shape[-1]), wanted.reshape(-1)) / 2
                off.backward()
                loss += off.item()
            torch.nn.utils.clip_grad_norm_(model.parameters(), 1.0)
            best.step(), best.zero_grad(set_to_none=True)
            if (step + 1) % 100 == 0: print('step %d, loss %.3f, %d s' % (step + 1, loss / 100, time.time() - since), flush=True); loss = 0
        os.makedirs(out, exist_ok=True)
        model.half().save_pretrained(out, safe_serialization=True)
        for name in ('vocab.json', 'merges.txt', 'tokenizer_config.json', 'tokenizer.json'): shutil.copy(os.path.join(folder, name), out)
        model.float()
    measure()


if __name__ == '__main__':
    if len(sys.argv) < 3: sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2], float(sys.argv[3]) if len(sys.argv) > 3 else 4)
