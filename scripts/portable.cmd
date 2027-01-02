@echo off
rem Run a portable CI job locally, in the image it builds in, from scripts\portable\Dockerfile.
rem Docker Desktop has to be running.
rem
rem   scripts\portable.cmd              Every stage of the clang job but threads.
rem   scripts\portable.cmd <stage>      One stage: libraries, render, moya, rgb, fuzz or threads.
rem   scripts\portable.cmd hip          hip.yml's Linux job: moya's HIP back end.
rem   scripts\portable.cmd whole        The whole tree with Clang, and every suite.
rem   scripts\portable.cmd whole gcc    The whole tree with GCC, and every suite.
rem   scripts\portable.cmd syntax       The C++ files the branch changes, checked with GCC and
rem                                     Clang. A second argument names the branch or commit to
rem                                     compare against.
rem
rem The clang job builds the libraries that need no window or device, and moya, with Clang
rem under the sanitizers. Its stages build and test the libraries, then the suite render, then moya,
rem then moya's RGB build, then fuzz the fuzz targets. The threads stage runs the editor's evaluator
rem under the thread sanitizer, in a container without Docker's default seccomp profile, which
rem refuses a system call the sanitizer makes.
rem
rem The container is given 10 GB of memory and no swap, and its builds run 6 jobs at once.
rem V3D_PORTABLE_MEMORY, such as 20g, and V3D_PORTABLE_JOBS set others. A compiler that needs more
rem memory than there is left is killed, and the build fails. Raise the one or lower the other then.
rem
rem The syntax stage reads OpenUSD's headers and the generated ones from a Windows build of the
rem tree, out\build\x64-Debug. V3D_PORTABLE_BUILD names another build directory. Without one, the
rem files that need those headers are named and not checked.
rem
rem The tree is mounted read-only. The builds, the vcpkg checkout and the binary cache live in
rem the Docker volume v3d-portable, so a second run reuses what the first one built.
rem "docker volume rm v3d-portable" starts again from cold.

setlocal

set "script=/usr/local/bin/v3d-portable %~1"
set "compiler="
set "security="
if not defined V3D_PORTABLE_MEMORY set "V3D_PORTABLE_MEMORY=10g"
if not defined V3D_PORTABLE_JOBS set "V3D_PORTABLE_JOBS=6"
set "limits=--memory %V3D_PORTABLE_MEMORY% --memory-swap %V3D_PORTABLE_MEMORY% -e V3D_JOBS=%V3D_PORTABLE_JOBS%"
if /i "%~1"=="whole" set "script=/usr/local/bin/v3d-whole"
if /i "%~1"=="threads" set "security=--security-opt seccomp=unconfined"
if /i "%~2"=="gcc" set "compiler=-e CC=gcc -e CXX=g++"

docker build -t v3d-portable "%~dp0portable" || exit /b 1
if /i "%~1"=="syntax" goto syntax
docker run --rm %limits% %security% %compiler% -v "%~dp0..:/src:ro" -v v3d-portable:/work v3d-portable bash %script%
exit /b

rem The files are listed here, since git refuses a mounted tree that another user owns
:syntax
if not defined V3D_PORTABLE_BUILD set "V3D_PORTABLE_BUILD=%~dp0..\out\build\x64-Debug"
set "windows="
for %%i in ("%V3D_PORTABLE_BUILD%") do if exist "%%~fi\" set windows=-v "%%~fi:/windows:ro"
set "changed=%TEMP%\v3d-changed-%RANDOM%.txt"
node "%~dp0portable\changed.ts" %2 > "%changed%"
if errorlevel 1 (
    del "%changed%"
    exit /b 1
)
docker run --rm -i %limits% %windows% -v "%~dp0..:/src:ro" -v v3d-portable:/work v3d-portable bash /src/scripts/portable/syntax.sh < "%changed%"
set "status=%errorlevel%"
del "%changed%"
exit /b %status%
