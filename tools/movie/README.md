# Pacific War+ victory movie

Made in the cloud on 26 Dec 2026 (Build 34 patches thread) from the intro movie of kiwitt's scenario
"The Road to War" (RtW_intro.bik, 720x468, 25 fps), at Tigran's request:
"replace road to war to Pacific War+ in movie same fonts and quote to appear under".

What changed against the original
- "The Road To War" is lifted off the orange WWII plate in every frame (the plate's colour and see-through
  amount were measured, the WWII letters behind the title were redrawn as straight strokes, and the fire
  scene behind the old letters was filled from the clean frames before the plate appears).
- "Pacific War+" is drawn in the same place, size and silver style (font: Tenor Sans, SIL Open Font License,
  widened to match the original lettering), fading in with the plate.
- The quote (Emperor Hirohito's surrender broadcast of 15 August 1945) appears line by line under the plate, then an
  attribution line (Cormorant Garamond italic, SIL OFL). The static red part is held 25 seconds longer so the
  quote can be read and heard: 43.6 s in all (the original is 18.4 s).
- Sound: the original music, lowered under the voice from 9.4 s until it ends at 17.4 s; from 9.4 s to 39.0 s,
  Emperor Hirohito reading the same passage in the 1945 broadcast: 加之敵ハ新ニ殘虐ナル爆彈ヲ使用シテ ...
  人類ノ文明ヲモ破却スヘシ (95.09 to 124.27 s of the source file), cut, levelled and mixed, nothing else changed.

Voice credit and licence
- Recording: Emperor Hirohito's surrender broadcast (Gyokuon-hoso), 15 August 1945. Original file on Wikimedia
  Commons: https://commons.wikimedia.org/wiki/File:Imperial_Rescript_on_the_Termination_of_the_War.ogg
- Noise-removed version used here: by Bcxfu75k on Wikimedia Commons (file 玉音放送ノイズ除去版.ogg),
  licensed CC BY-SA 4.0: https://creativecommons.org/licenses/by-sa/4.0/
- Changes: one passage cut out, compressed and raised in level, mixed over kiwitt's music.
- Because the voice track is adapted CC BY-SA material, the movie's soundtrack is shared under the same licence,
  CC BY-SA 4.0. This does not change the licence of anything else in the mod.

How the passage was found (no speech recognition in the cloud): the whole rescript was written out in kana
(scripts/text.py, 1195 morae, 74 phrases), the speech in the file was split at its pauses (scripts/vad.py), and
the phrases were matched to the speech by length (scripts/align.py). Two settings gave the same result. Checks:
the three parallel phrases 朕カ陸海將兵ノ勇戰 / 朕カ百僚有司ノ勵精 / 朕カ一億衆庶ノ奉公 land on three
equal speech blocks; the passage starts and ends at 1.0 s and 1.2 s pauses (sentence breaks); and the Commons
player shows the English subtitle "Moreover, the enemy..." at 97.6 s, two seconds after the cut starts.

Files
- PacificWarPlus_Victory.mp4: the finished movie (H.264, near lossless), to be turned into Bink.
- scripts/: how the frames and the voice track were made (Python and ffmpeg; paths point to the cloud workspace, kept as a record).

Turning it into Bink (Civ4 plays only Bink 1 .bik movies). This has to be done on the PC: RAD Game Tools'
site cannot be reached from the cloud.
1. Install RAD Video Tools (free) from https://www.radgametools.com/bnkdown.htm
2. Done on 26 Dec 2026 (build-34 d0a56fb) from the command line:
       radvideo64.exe binkc <mp4> <bik> /Bink1Old /SoundCompress1 /DataRate600000
   /Bink1Old is required: without it RAD Video Tools makes Bink 2, which Civ4 (Bink player 1.8) cannot play.
   In the window ("Bink it!") pick the old Bink 1 format for the same reason.
3. Output file: Assets\Art\Movies\Victory\PacificWarPlus_Victory.bik (Bink 1, ending .bik, not .bk2),
   keep "Compress audio" on, quality as offered, press "Bink".
4. Merge the branch victory-movie (it points every victory type at the movie), after step 5.
5. Copy CIV4ArtDefines_Movie.xml from the game's Beyond the Sword\Assets\XML\Art folder into the mod's
   Assets\XML\Art folder and add this entry inside <MovieArtInfos>:
       <MovieArtInfo>
           <Type>ART_DEF_MOVIE_VICTORY_PACIFIC_WAR_PLUS</Type>
           <Path>Art/Movies/Victory/PacificWarPlus_Victory.bik</Path>
       </MovieArtInfo>
   Without this entry the game reports the new movie type as missing, so steps 4 and 5 go in together.
