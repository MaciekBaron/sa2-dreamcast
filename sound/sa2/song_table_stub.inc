	mAlignWord
	.global C_DECL(dummy_song_header)
C_DECL(dummy_song_header):
	.byte 0, 0, 0, 0, 0, 0, 0, 0

	mAlignWord
	.global C_DECL(gSongTable)
C_DECL(gSongTable):
	.rept 507
	mPtr C_DECL(dummy_song_header)
	.short 0
	.short 0
	.endr
