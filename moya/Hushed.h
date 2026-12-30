/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

namespace v3d::moya {

/**
 * Drops what the process writes to stderr while it lives, what libraries write included. Nothing
 * is dropped where the process has no stderr, or where it cannot be put aside.
 *
 * stderr is one for the whole process, so no other thread may write to it meanwhile.
 **/
class Hushed final {
 public:
    Hushed();

    Hushed(const Hushed &) = delete;
    Hushed & operator=(const Hushed &) = delete;
    Hushed(Hushed &&) = delete;
    Hushed & operator=(Hushed &&) = delete;

    /** Gives stderr back the file it wrote to. **/
    ~Hushed();

 private:
    /** The descriptor of stderr. **/
    int number_;
    /** A copy of the descriptor, on the file stderr wrote to, or -1 when nothing is dropped. **/
    int kept_ { -1 };
};

};  // namespace v3d::moya
