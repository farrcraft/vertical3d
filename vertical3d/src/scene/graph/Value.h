/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <stdexcept>
#include <type_traits>
#include <typeindex>
#include <utility>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::graph {

/**
 * A value of any type that never changes. A copy shares what it holds.
 *
 * A value that holds a pointer holds a pointer to const, so that nothing given it can write
 * through it.
 **/
class Value final {
 public:
    /**
     * Hold something, by moving or copying it.
     **/
    template <typename T>
    static Value of(T&& held) {
        using Held = std::remove_cvref_t<T>;
        return Value(boost::make_shared<const Held>(std::forward<T>(held)), typeid(Held));
    }

    /**
     * @return what is held, which lasts as long as any copy of the value does
     * @throws std::logic_error when it is of another type
     **/
    template <typename T>
    const T& as() const {
        if (type_ != typeid(T)) {
            throw std::logic_error("a value was read as a type it does not hold");
        }
        return *static_cast<const T*>(held_.get());
    }

 private:
    Value(const boost::shared_ptr<const void>& held, std::type_index type) : held_(held), type_(type) {
    }

    boost::shared_ptr<const void> held_;
    std::type_index type_;
};

};  // namespace v3d::editor::scene::graph
