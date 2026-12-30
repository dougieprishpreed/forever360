@echo off
rem forever360: builds tools\shader_library\build\shader_library.exe (main.c with the renderer's decompilers, from
rem deps\ps3recomp). Then, from the repository's root:
rem   tools\shader_library\build\shader_library.exe "Katamari Forever [BLUS30336]\PS3_GAME\USRDIR\kdp_ps3_os.DAT" <dir>
rem   tools\hlsl_cache\build\hlsl_cache.exe work\shaders\xspirv_lib <dir>\*.hlsl   (each file by name)
rem and the pack from work\shaders\xspirv_lib (docs\NOTES.md, hw71).
setlocal
set HERE=%~dp0
set V=%HERE%..\..\deps\ps3recomp
if not exist "%HERE%build" mkdir "%HERE%build"
"C:\Program Files\LLVM\bin\clang.exe" -O1 -w -D_CRT_SECURE_NO_WARNINGS -I"%V%\libs\video" -I"%V%\include" -I"%V%" ^
  -o "%HERE%build\shader_library.exe" "%HERE%main.c" "%V%\libs\video\rsx_fp_decompiler.c" ^
  "%V%\libs\video\rsx_vp_decompiler.c" "%V%\libs\video\rsx_hlsl_xenos.c" || exit /b 1
