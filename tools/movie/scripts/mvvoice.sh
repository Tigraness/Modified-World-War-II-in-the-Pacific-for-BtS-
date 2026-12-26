# Hirohito's voice for the victory movie (cloud record; paths point to the cloud workspace).
# Source: Bcxfu75k's noise-removed version of the 1945 broadcast (Wikimedia Commons, CC BY-SA 4.0).
# Passage 加之敵ハ新ニ殘虐ナル爆彈ヲ使用シテ ... 人類ノ文明ヲモ破却スヘシ = 95.09-124.27 s of that file
# (found by text.py + align.py; see README). Cut with a little silence each side:
ffmpeg -y -ss 94.95 -to 124.55 -i voice_source.ogg -ac 1 -ar 44100 cut.wav
ffmpeg -y -i cut.wav -af "highpass=f=70,acompressor=threshold=-26dB:ratio=3:attack=5:release=150:makeup=1,volume=13dB,alimiter=limit=0.89:attack=2:release=60:level=disabled" cutc.wav
# Mix (python, see README): voice starts at 9.40 s (with the first quote line), kiwitt's music lowered to 35% from
# 9.0-9.7 s until it ends at 17.4 s, then alimiter at 0.95. Video: mvbuild.py with HOLD=630 (1090 frames, 43.6 s).
