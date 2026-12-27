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

If there is one, step 2 is its: it gets up to three sentences and makes the answer of them ("how much fuel is left": "58 percent."). It adds no knowledge, and an answer with
words that are not in the sentences is dropped for the sentence itself. Of 727 questions it changed 28 answers, so nobody misses much without it.

It is SmolLM2-360M-Instruct with 8 bits a weight, run by `src/mother/model.*`: two threads of the lowest priority, no library. It is not in the players' zip. To add it:

    python3 tools/mother/pack_model.py <the model's folder, from Hugging Face> <out>

and put `model.bin` and `words.bin` into the zip's folder `app/mother` before the setup is started. The app is 407 MB larger, and so is what it has in memory, but only while someone is seated.

Measured on a Quest 3 with the game running: read in 0.5 to 0.9 s, an answer in 1.8 to 2.5 s, and about 50 frames of each such answer came late. Answers without the model cost nothing that shows.
