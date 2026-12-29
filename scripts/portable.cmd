@echo off
rem Run a portable CI job locally, in the image it builds in, from scripts\portable\Dockerfile.
rem Docker Desktop has to be running.
rem
rem   scripts\portable.cmd              Every stage of the clang job but threads.
rem   scripts\portable.cmd <stage>      One stage: libraries, moya, rgb, fuzz or threads.
rem   scripts\portable.cmd hip          hip.yml's Linux job: moya's HIP back end.
rem   scripts\portable.cmd whole        The whole tree with Clang, and every suite.
rem   scripts\portable.cmd whole gcc    The whole tree with GCC, and every suite.
rem
rem The clang job builds the libraries that need no window or device, and moya, with Clang
rem under the sanitizers. Its stages build and test the libraries, then moya, then
rem moya's RGB build, then fuzz the fuzz targets. The threads stage runs the editor's evaluator
rem under the thread sanitizer, in a container without Docker's default seccomp profile, which
rem refuses a system call the sanitizer makes.
rem
rem The tree is mounted read-only. The builds, the vcpkg checkout and the binary cache live in
rem the Docker volume v3d-portable, so a second run reuses what the first one built.
rem "docker volume rm v3d-portable" starts again from cold.

setlocal

set "script=/usr/local/bin/v3d-portable %~1"
set "compiler="
set "security="
if /i "%~1"=="whole" set "script=/usr/local/bin/v3d-whole"
if /i "%~1"=="threads" set "security=--security-opt seccomp=unconfined"
if /i "%~2"=="gcc" set "compiler=-e CC=gcc -e CXX=g++"

docker build -t v3d-portable "%~dp0portable" || exit /b 1
docker run --rm %security% %compiler% -v "%~dp0..:/src:ro" -v v3d-portable:/work v3d-portable bash %script%
