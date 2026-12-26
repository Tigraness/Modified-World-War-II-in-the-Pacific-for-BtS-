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
  attribution line (Cormorant Garamond italic, SIL OFL). The static red part is held 13 seconds longer so the
  quote can be read: 31.4 s in all (the original is 18.4 s).
- Sound: the original music, unchanged; it ends at 17.4 s, the rest is silent while the quote is read.

Files
- PacificWarPlus_Victory.mp4: the finished movie (H.264, near lossless), to be turned into Bink.
- scripts/: how the frames were made (Python; paths point to the cloud workspace, kept as a record).

Turning it into Bink (Civ4 plays only Bink 1 .bik movies). This has to be done on the PC: RAD Game Tools'
site cannot be reached from the cloud.
1. Install RAD Video Tools (free) from https://www.radgametools.com/bnkdown.htm
2. Open RAD Video Tools, select tools\movie\PacificWarPlus_Victory.mp4, press "Bink it!".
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
