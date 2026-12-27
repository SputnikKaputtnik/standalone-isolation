#!/usr/bin/env python3
"""MU-TH-UR's language model as src/mother/model.cpp reads it:   python3 pack_model.py <the model's folder> <out folder>

The model is HuggingFaceTB/SmolLM2-360M-Instruct (Apache License 2.0), as Hugging Face has it: config.json, model.safetensors, vocab.json, merges.txt and
tokenizer_config.json. Its weights get 8 bits each: 32 in a row share a scale. Needs numpy. Out come model.bin (407 MB) and words.bin (1 MB)."""
import json, os, struct, sys
import numpy as np


def tensors(path):
    """name -> its numbers, one at a time."""
    size, = struct.unpack('<Q', open(path, 'rb').read(8))
    all_ = np.memmap(path, 'u1', 'r')
    names = json.loads(bytes(all_[8:8 + size]))
    def read(name):
        is_ = names[name]
        begin, end = is_['data_offsets']
        raw = all_[8 + size + begin:8 + size + end]
        if is_['dtype'] == 'BF16': x = (raw.view('<u2').astype('<u4') << 16).view('<f4')
        elif is_['dtype'] in ('F16', 'F32'): x = raw.view('<f2' if is_['dtype'] == 'F16' else '<f4').astype('<f4')
        else: raise SystemExit('weights of a kind this does not know: ' + is_['dtype'])
        return x.reshape(is_['shape'])
    return read


def model(folder, to):
    c, read = json.load(open(os.path.join(folder, 'config.json'))), tensors(os.path.join(folder, 'model.safetensors'))
    with open(to, 'wb') as f:
        f.write(struct.pack('<8i', 0x3148544D, *(c[n] for n in ('hidden_size', 'intermediate_size', 'num_hidden_layers', 'num_attention_heads', 'num_key_value_heads', 'vocab_size')), 0))
        def matrix(name):
            w = read(name)
            w = w.reshape(w.shape[0], -1, 32)
            scale = np.abs(w).max(2) / 127
            f.write(scale.astype('<f4').tobytes() + np.rint(w / np.maximum(scale, 1e-12)[..., None]).astype('i1').tobytes())
        def vector(name): f.write(read(name).astype('<f4').tobytes())
        matrix('model.embed_tokens.weight')
        for i in range(c['num_hidden_layers']):
            p = f'model.layers.{i}.'
            vector(p + 'input_layernorm.weight')
            for n in 'qkvo': matrix(p + f'self_attn.{n}_proj.weight')
            vector(p + 'post_attention_layernorm.weight')
            for n in ('gate', 'up', 'down'): matrix(p + f'mlp.{n}_proj.weight')
        vector('model.norm.weight')


def words(folder, to):
    """The words' bytes, by number, and which two of them make another: the first pair first."""
    at = json.load(open(os.path.join(folder, 'vocab.json'), encoding='utf-8'))
    special = {t['content'] for t in json.load(open(os.path.join(folder, 'tokenizer_config.json'), encoding='utf-8'))['added_tokens_decoder'].values()}
    # Its files show every byte as a letter: those that are none of their own are numbered from 256 on.
    own = [*range(33, 127), *range(161, 173), *range(174, 256)]
    byte = {chr(b): b for b in own} | {chr(256 + i): b for i, b in enumerate(b for b in range(256) if b not in own)}
    pairs = [l.split(' ') for l in open(os.path.join(folder, 'merges.txt'), encoding='utf-8').read().split('\n') if l and not l.startswith('#version')]
    with open(to, 'wb') as f:
        f.write(struct.pack('<3I', 0x31575448, len(at), len(pairs)))
        for w in sorted(at, key=at.__getitem__):
            b = w.encode() if w in special else bytes(byte[c] for c in w)
            f.write(bytes([len(b)]) + b)
        for a, b in pairs: f.write(struct.pack('<3I', at[a], at[b], at[a + b]))


if __name__ == '__main__':
    if len(sys.argv) != 3: raise SystemExit(__doc__)
    folder, out = sys.argv[1:]
    os.makedirs(out, exist_ok=True)
    model(folder, os.path.join(out, 'model.bin')), words(folder, os.path.join(out, 'words.bin'))
    for n in ('model.bin', 'words.bin'): print('%s: %d bytes' % (n, os.path.getsize(os.path.join(out, n))))
