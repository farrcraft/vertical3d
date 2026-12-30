/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <functional>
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
     *
     * @param beyond about how many bytes it holds outside itself, such as in a list, that nothing
     *        else keeps
     **/
    template <typename T>
    static Value of(T&& held, std::size_t beyond = 0) {
        using Held = std::remove_cvref_t<T>;
        return Value(boost::make_shared<const Held>(std::forward<T>(held)), typeid(Held), sizeof(Held) + beyond);
    }

    /**
     * Hold something that its owner goes on changing in place, such as the geometry a mesh item
     * holds. The owner makes another value after each change.
     *
     * @param copy makes a value that holds a copy of it, which never changes
     **/
    template <typename T>
    static Value live(T&& held, const std::function<Value()>& copy) {
        Value value = of(std::forward<T>(held));
        value.copy_ = boost::make_shared<Copy>(Copy{ .make = copy });
        return value;
    }

    /**
     * What another thread can read while the owner changes what is held: a copy of a live() value,
     * and the value itself for any other. The copy is made once, when this is first asked for, so
     * only the owner's thread asks for it.
     **/
    const Value& still() const {
        if (!copy_) {
            return *this;
        }
        if (!copy_->made) {
            copy_->made = boost::make_shared<const Value>(copy_->make());
        }
        return *copy_->made;
    }

    /**
     * @return whether two values hold one thing, and not only equal ones
     **/
    bool shares(const Value& other) const noexcept {
        return held_ == other.held_;
    }

    /**
     * @return about how many bytes what is held takes
     **/
    std::size_t bytes() const noexcept {
        return bytes_;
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
    /**
     * How a copy of a live() value is made, and the copy once it is.
     **/
    struct Copy final {
        std::function<Value()> make;
        boost::shared_ptr<const Value> made{};
    };

    Value(const boost::shared_ptr<const void>& held, std::type_index type, std::size_t bytes) : held_(held), type_(type), bytes_(bytes) {
    }

    boost::shared_ptr<const void> held_;
    std::type_index type_;
    std::size_t bytes_;
    boost::shared_ptr<Copy> copy_{};    // or empty for a value that is not live
};

};  // namespace v3d::editor::scene::graph
