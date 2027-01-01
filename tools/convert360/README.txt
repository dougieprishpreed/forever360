360convert for forever360
=========================

This prepares your own copy of Katamari Forever (PS3, North American release BLUS30336) for forever360.

What you need
- The f360.xex you built.
- Your disc dump of the game: the whole PS3_GAME folder.
- The EBOOT.elf your build used, if you have it. Without it, 360convert needs the internet once (37 MB), or the RPCS3
  you already have.
- Free space: about 2 GB for English only, about 4 GB for all languages.

Steps
1. Put your f360.xex in a folder named forever360 beside 360convert.cmd:
       360convert.cmd
       forever360\f360.xex
2. Run 360convert.cmd and choose EBOOT.BIN in your game's PS3_GAME\USRDIR folder. (Or drop EBOOT.BIN on
   360convert.cmd.)
3. Choose the movies: English only, or all languages (English, French, Italian and Spanish).
4. If it can't find an EBOOT.elf in the forever360 folder or beside EBOOT.BIN, press Enter to let it download RPCS3
   from its official releases. RPCS3 decrypts a copy of EBOOT.BIN, and 360convert deletes it again. Or type 2 and
   choose the rpcs3.exe you have.
5. When it's done, copy the forever360 folder to your console's drive, for example as Apps\forever360, and start
   f360.xex.

If it stops partway, run it again. It keeps what is already done.

Languages
The movies are the only files with a separate copy for each language, in forever360\disc\PS3_GAME\USRDIR\Movie:
    OsEn  English
    OsFr  French
    OsIt  Italian
    OsSp  Spanish
You can delete the folders you don't use. For Spanish alone, keep OsSp and delete OsEn, OsFr and OsIt. Keep
OPENING.pam and OPENING.mpg: the opening plays before the game knows your language, whatever it is.

What ends up in the forever360 folder
    f360.xex      from your build
    EBOOT.elf     the game's program, decrypted
    rehost.bin    made from EBOOT.elf
    disc\         the game's files, with the converted movies
The game adds a gamedata folder (your save) and its log files when you play.
