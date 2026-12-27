# MU-TH-UR's console

The Torrens has a MU-TH-UR room like the Nostromo's, whole, behind a door without power: nobody gets in there in the original. Here the door opens, the wall
lights up, and the player can sit down, type a question, and is answered on her monitor. Nothing of the first level changes by it.

## The room

`tools/recomp/runtime/muthr.c`. The level's script (`world/commands.bin`) says that the door is without power and that ten fields of the wall are off, each in a value of
its own. They are set as the game reads the script, in memory; the player's files stay as they are. The monitor at the chair is a part without a film. It is told to the
app with the material of a running one, whose picture no part of this level shows, and from then on what it shows is ours (640 x 480, `src/scene/muthr_text.h`).

## The console

`src/viewer/mother.h`, `prompt_picture.h`. Within 1.4 m of the chair A sits the player down, behind a blink; B gets up, to where they stood. While seated a keyboard floats over the
monitor, for either hand's ray and trigger. The game hears of its menu alone meanwhile. A scene, a loaded save or another level ends it at once.

The debug panel's Levels tab has "To MU-TH-UR's console": from anywhere on the Torrens to beside the chair. The game takes her there by 0.3 m a step, so from the other end of the ship it is dark
for 4 to 5 seconds. Opened over the game's own menu, it waits until that is closed.

## What is heard

`src/viewer/mother_sound.*`, a stream of its own that is open only while someone is in the room. All of it is the game's: strokes out of `Play_Interact_Keyboard`, two recordings of
`Play_Nostromo_Mother_Approach` (as the player comes in; as she comes up), and one of `Play_Torrens_Bridge_Computer_04` while her words appear.

The app cannot carry them, so the PC's setup makes `keys.bin` out of the player's own copy: `tools/setup/mother.py`, in Python alone, in some seconds. It has a decoder for Wwise's Vorbis,
whose codebooks are in the game's program. By itself:

    python3 tools/setup/mother.py <the game's Linux version> [<its second depot>] keys.bin

## What she says

`src/mother/cards.txt` is all she knows, a sentence a line, each marked: from the game, from the film, from the fans' wiki, or made up here (birthdays, the menu, what is in the hold). It is read
on the headset, so a new sentence needs no build. `src/mother/mind.*` finds what fits:

1. A question that stands over a sentence (`? how old is the ship / when was the ship built`) is answered with it. That is most of what is asked: about 2000 wordings.
2. Else the words are looked for in all sentences, rare ones counting more, and the best one is the answer.
3. "He" and "she" are whoever was spoken of last ("who is kane", "how did he die"). The `@ he` and `@ she` lines on top of the cards name the people.
4. What is classified she declines, and what she has nothing on she says so. The time is the headset's.

She thinks for 1.8 s before she says anything. The original does not hurry either.

### With a language model

If there is one, step 2 is its: it is shown the ten sentences that fit best and names the right one, or none of them, and whether that is a yes or a no. What she says is always a sentence of the cards,
at most with "Affirmative." or "Negative." before it, so it can make nothing up. The ten are found by their words, by the questions of the cards (`?`, and `~`: more of them, only for this), and by
what the words mean to the model (`Cards::near`).

What it is good for are questions in the player's own words. 70 of them, written before the result was known, asked in this program on a PC, the answers judged by hand:

| | right, of 60 | declined, of 10 without an answer |
|---|---|---|
| without a model | 34 | 3 |
| SmolLM2-360M as it comes, making the answer of three sentences | 36 | 3 |
| the same, trained to pick | 54 | 10 |

It is SmolLM2-360M-Instruct, trained by `tools/mother/train_model.py`, with 8 bits a weight, run by `src/mother/model.*`: two threads of the lowest priority, no library. It is not in the players' zip.
To add it, put [`model.bin` and `words.bin`](https://github.com/SputnikKaputtnik/standalone-isolation/releases/tag/mother-model-1) into the zip's folder `app/mother` before the setup is started. The app
is 407 MB larger, and so is what it has in memory, but only while someone is seated. To make them yourself (ten minutes on a graphics card with 12 GB):

    python3 tools/mother/train_model.py <the folder of SmolLM2-360M-Instruct, from Hugging Face> <trained>
    python3 tools/mother/pack_model.py <trained> <out>

New sentences can be added without training it again, but how well it picks those has not been measured. The model as it comes will not do here: it was never taught to answer with a letter.

Not measured on the headset yet. It reads 203 numbers for a question on average, 258 at most; at the speed of the model before it, with the game running, that is 2 to 3 s. That one was read in 0.5 to 0.9 s, and
about 50 frames of each of its answers of 1.8 to 2.5 s came late. Answers without the model cost nothing that shows.
