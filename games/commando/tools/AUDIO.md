# Remix audio drop-in list

The reviewed Remix masters are in `data/sfx/`. Press **T** to compare the original B set, or start with `./build/commando --demo --sfx`. Press **Shift+R** to replay the helicopter. The trial bank only overrides the nine files in `data/sfx/trial/`. Both banks use the same music. Classic uses the original tape driver.

| Choice | Active WAVs |
|---|---|
| A, generated | rotor.wav |
| A, rendered from the tape effects | pickup.wav, throw.wav, direct-hit.wav, death.wav, select.wav, extra-life.wav |
| B, shared with trial | armor.wav, finale.wav |
| New recordings | enemy.wav, rocket.wav |
| Shared with trial | rifle.wav, auto.wav, reload.wav, blast.wav, impact.wav, commando.wav |

Paths under `archive/` refer to local development snapshots outside Git.

The sound review (`archive/audio/review/index.html`) retains the original A/B labels. Its initial selections reflect the approved mix. The New buttons play the replacement effects. The tape masters omit the first silent PAL frame and trailing silence from the review clips. The enemy shot and rocket are trimmed from the 3.5 s and 1.2 s Sound takes in `archive/audio/choices/`. The game reads its active WAV and MP3 files from data or the packed archive. Refresh a packed archive with `ninja pack` after editing assets.

Durations for replacement recordings are editing targets. Mono 48 kHz, 16-bit PCM WAV works well. Leave headroom for several voices at once. Try peaks around −9 dBFS for the player, −15 dBFS for enemies and −6 dBFS for blasts.

| File | Sound to source | Length |
|---|---|---|
| rifle.wav | Close carbine burst with its natural tail | 1066 ms |
| reload.wav | Magazine release, insertion and bolt | 1000 ms |
| auto.wav | Continuous full-auto loop | 1408 ms |
| enemy.wav | More distant rifle shot with a thin outdoor reflection | 180–320 ms |
| blast.wav | Grenade detonation, short bass punch followed by dirt and debris | 600–950 ms |
| throw.wav | Grenade lever snapping free and a quick cloth swish | 160–300 ms |
| rocket.wav | Launcher pop and outgoing exhaust hiss | 300–550 ms |
| direct-hit.wav | Hard metal impact from a grenade striking a vehicle | 180–350 ms |

| File | Additional one-shot | Length |
|---|---|---|
| pickup.wav | Grenade resupply, steel clips rattling | 200–350 ms |
| death.wav | Player falls, grunt with gear hitting soil | 450–800 ms |
| armor.wav | Armored vehicle appears, engine rev and track clatter | 700–1200 ms |
| finale.wav | Final demolition sequence, rolling secondary blasts | 3–5 s |
| select.wav | Name entry shot, short target ping | 100–180 ms |
| extra-life.wav | Bonus confirmation, double mechanical bell | 350–600 ms |
| rotor.wav | Helicopter pass, approach from the right and depart left | 2520 ms |

The rifle, blast and rotor cues have synthesized fallbacks. Enemy fire and rockets are optional extra layers. Other missing cues use the original tape driver. Bullet impacts fall back to a short synthesized hit. Grenade blasts have a dedicated voice with soft saturation in both sets. Leave a long explosion off the direct hit. Classic always uses the tape driver.

## Remix field recordings

Both banks use the final three shots and echo from the previous M4 burst (`archive/audio/pre-magazine/rifle.wav`), starting at 494 ms with a 5 ms fade-in. Each tap starts one stereo voice. Holding Z switches to the automatic loop on the fourth round. Releasing Z fades the loop over 35 ms.

The [automatic loop](../data/sfx/auto.wav) uses 7.212–8.620 seconds of the supplied M4A1 Full Auto recording. The first 10 ms blend into the loop with equal-power weights. The previous loop (`archive/audio/pre-magazine/auto.wav`) was raised by 1.40× with soft peak limiting at 192 kHz and 0.4 dB of output attenuation. The 48 kHz float file contains 67,584 frames.

[Reload](../data/sfx/reload.wav) uses the 1.6-second Sound take in archive/audio/choices. The release, insertion and closing clicks accompany the magazine change. Listen to the mixer test (`archive/audio/review/taps.wav`).

The earlier processed burst (`archive/audio/previous-wavs/m4-processed.wav`) is archived separately.

The voice in `data/sfx/commando.wav` comes from the supplied `commando.mp3`. It plays once when the Remix title appears, including after the leaderboard closes. The mono recording has a high-pass filter, 14 dB input gain and a peak limiter.

The previous rifle (`archive/audio/previous-wavs/rifle.wav`) combines qubodup’s [M4A1 shot 1](https://freesound.org/people/qubodup/sounds/854176/) and [shot 2](https://freesound.org/people/qubodup/sounds/854177/). The blast combines qubodup’s [training-ground grenade](https://freesound.org/people/qubodup/sounds/162363/) with the low end of Kodack’s [Deep Explosion](https://freesound.org/people/Kodack/sounds/258195/). Those four Freesound sources are marked CC0.

## Music

Remix streams the supplied 48 kHz stereo MP3 remasters from [data/music](../data/music/). The previous runtime WAVs (`archive/audio/previous-wavs/`) are archived separately. Sound effects still use WAV.

| Screen | Recording | Remix filename |
|---|---|---|
| Gameplay | Commando Main Theme, 2:50 | main.mp3 |
| Copper-bar intro | Original C64 menu music | Tape driver |
| Title | Same stream as gameplay | main.mp3 |
| High-score name entry | Commando High Score, 2:43.44 | name.mp3 |
| Score table | Continues the high-score track or starts it when opened directly | scores.mp3 overrides name.mp3 |
| Mission report | Commando Stage Complete, 0:11.12 | report.mp3 |

Space starts the main loop. Starting a game keeps the same voice playing. Stage reports and browsing scores with H pause that voice and resume it at the same position. After game over, returning from the leaderboard to the title starts a fresh loop.

The report plays once. Remix holds the completed message while the stream finishes, including during demo playback. Z or a left click skips ahead after the text appears in normal play. Other tracks loop. Missing music falls back to the tape driver. Tab crossfades over 55 ms while both versions continue running. Replacement recordings with different timing or loop lengths may drift relative to the tape. Classic uses only the tape driver for effects and music. Pause stops the music clock.

Remove any `commando.hbs` next to the executable and restart to hear loose edits. Run `ninja -C build pack` from the project directory to refresh the archive.

## Gameplay voices

Both Remix banks share these 48 kHz mono WAV masters under `data/sfx/`. Overwrite any of them to change that line. Keep the filenames and restart the game. Refresh the archive when using packed data.

| File | Line | Trigger |
|---|---|---|
| rescue.wav | Thanks, man! I owe you. | Prisoner freed after both guards fall |
| showtime.wav | It's showtime! | Opening of stage 1 after the drop |
| diplomacy.wav | Diplomacy has failed. | Opening of stage 2 |
| bleed.wav | I ain't got time to bleed. | First respawn each stage |
| catch.wav | Catch! | First grenade throw |
| have-a-blast.wav | Have a blast! | Second grenade throw |
| dodge.wav | Dodge this. | Third grenade throw |
| assembly.wav | Some assembly required. | Second grenade kill response |
| 640k.wav | 640K ought to be enough. | Rare rifle kill |
| my-machine.wav | Works on my machine. | Rare rifle kill |
| mission.wav | Another successful diplomatic mission. | Victory walk through the gate, continuing over the report or finale |
| bubblegum.wav | I'm all out of bubble gum. | Grenade kill |
| delivery.wav | Special delivery! | Alternate grenade kill |
| back.wav | I'll be back. | One in three deaths, after a short delay |
| rock.wav | Let's rock! | First fortress wave in stages 1 and 3 |
| dance.wav | Let's dance! | First fortress wave in stage 2 |

Each computer joke has a 1 in 200 chance per eligible rifle kill before the boss. The pair shares a limit of one joke per stage. Throw lines rotate when dialogue is clear. Grenade kill responses rotate independently with a twelve-second cooldown measured in simulation time. The music and weapons dip during speech. The hero uses the natural pitch of `archive/audio/voices/action.wav` and its Sound continuation `archive/audio/voices/showtime.wav`. Earlier pitch-shifted hero WAVs are in `archive/audio/voices/deep/`.

## Scene audio

Both Remix sound banks share these files in `data/sfx/`. The three soundtrack masters stay in `data/music/`. All level changes happen during playback.

| File | When it plays |
|---|---|
| menu-ambience.mp3 | Loops softly while the title is visible after the intro |
| casings.wav | The first loud clink coincides with the brass landing at normal speed, repeated in groups during sustained fire |
| censor.wav | Three bleeps on occasional bullet kills, with a nine-second cooldown |
| radio.wav | Five minutes of looping chatter by the first crate and barrel on the left in stage 1 |
| saddam.mp3 | When the general comes through the first gate |
| jukebox.mp3 | The bouncing cassette player on the left before the stage 2 underpass |
| siren.wav | Once on entering the airfield |
| final-boss.mp3 | About 6.5 seconds before the third fortress fight at full speed, with the theme at 10% of its usual gain |

The radio and cassette player get louder as you approach. Pause preserves their playback positions. The menu ambience and radio stream from disk. The other scene samples load during the intro.
