/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Hushed.h"

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

#include <cstdio>

namespace v3d::moya {

namespace {

#ifdef _WIN32
/** A file that keeps nothing written to it, or null when it cannot be opened. **/
std::FILE * nowhereFile() {
    std::FILE * file = nullptr;
    return ::fopen_s(&file, "NUL", "w") == 0 ? file : nullptr;
}

int numberOf(std::FILE * file) {
    return ::_fileno(file);
}

int copyOf(int number) {
    return ::_dup(number);
}

/** Makes one descriptor another's file, and closes nothing else. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the file, then the descriptor given it
void give(int file, int number) {
    static_cast<void>(::_dup2(file, number));
}

void close(int number) {
    static_cast<void>(::_close(number));
}
#else
/** A file that keeps nothing written to it, or null when it cannot be opened. **/
std::FILE * nowhereFile() {
    return std::fopen("/dev/null", "w");
}

int numberOf(std::FILE * file) {
    return ::fileno(file);
}

int copyOf(int number) {
    return ::dup(number);
}

/** Makes one descriptor another's file, and closes nothing else. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the file, then the descriptor given it
void give(int file, int number) {
    static_cast<void>(::dup2(file, number));
}

void close(int number) {
    static_cast<void>(::close(number));
}
#endif

};  // namespace

Hushed::Hushed() : number_(numberOf(stderr)) {
    // a program started with no stderr has a negative descriptor, which cannot be copied
    if (number_ < 0) {
        return;
    }
    std::FILE * const nowhere = nowhereFile();
    if (nowhere == nullptr) {
        return;
    }
    std::fflush(stderr);
    kept_ = copyOf(number_);
    if (kept_ >= 0) {
        give(numberOf(nowhere), number_);
    }
    std::fclose(nowhere);
}

Hushed::~Hushed() {
    if (kept_ >= 0) {
        std::fflush(stderr);
        give(kept_, number_);
        close(kept_);
    }
}

};  // namespace v3d::moya
