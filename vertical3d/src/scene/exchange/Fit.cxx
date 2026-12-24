/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Fit.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <optional>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange {

namespace {

/** One value for each thing, each measured in the distance allowed for it. **/
using Vector = std::vector<glm::vec3>;
/** Rows of numbers. **/
using Matrix = std::vector<std::vector<double>>;

// the shares of the distance allowed that each part of the fit may use
constexpr float SPANNED = 0.25F;    /**< how far the first directions found may leave a frame **/
constexpr float FITTED = 0.95F;     /**< how far the directions kept may leave one **/
constexpr float DROPPED = 0.05F;    /**< how far the sides left out may move a thing between them **/

double dot(const Vector& one, const Vector& other) {
    double sum = 0.0;
    for (std::size_t each = 0; each < one.size(); each++) {
        sum += static_cast<double>(glm::dot(one[each], other[each]));
    }
    return sum;
}

void addTo(Vector* to, const Vector& direction, double amount) {
    const auto by = static_cast<float>(amount);
    for (std::size_t each = 0; each < to->size(); each++) {
        (*to)[each] += direction[each] * by;
    }
}

/**
 * The furthest any thing is from where it should be.
 **/
float furthest(const Vector& vector) {
    float most = 0.0F;
    for (const glm::vec3& each : vector) {
        most = std::max(most, glm::dot(each, each));
    }
    return std::sqrt(most);
}

/**
 * Take from the frames the directions that hold them to within SPANNED, each the frame that was
 * furthest out when it was taken. Each frame is left with what no direction holds.
 *
 * @param directions gains each direction, of length 1 and square to the others
 * @return how far each frame goes along each direction
 **/
Matrix span(std::vector<Vector>* frames, std::vector<Vector>* directions) {
    Matrix along(frames->size());
    while (directions->size() < frames->size()) {
        std::size_t worst = 0;
        float most = 0.0F;
        for (std::size_t frame = 0; frame < frames->size(); frame++) {
            if (const float out = furthest((*frames)[frame]); out > most) {
                worst = frame;
                most = out;
            }
        }
        if (most <= SPANNED) {
            break;
        }
        const Vector& taken = (*frames)[worst];
        Vector direction(taken.size(), glm::vec3(0.0F));
        addTo(&direction, taken, 1.0 / std::sqrt(dot(taken, taken)));
        for (std::size_t frame = 0; frame < frames->size(); frame++) {
            along[frame].push_back(dot((*frames)[frame], direction));
            addTo(&(*frames)[frame], direction, -along[frame].back());
        }
        directions->push_back(std::move(direction));
    }
    return along;
}

/**
 * Turn two columns of a matrix into each other, by an angle's cosine and sine.
 **/
void turnColumns(Matrix* matrix, std::size_t one, std::size_t other, double cosine, double sine) {
    for (std::vector<double>& row : *matrix) {
        const double first = row[one];
        const double second = row[other];
        row[one] = (cosine * first) - (sine * second);
        row[other] = (sine * first) + (cosine * second);
    }
}

/**
 * The directions a square symmetric matrix only stretches, as the columns of a matrix, those it
 * stretches most first. Found by Jacobi's rotations, each of which makes one pair of its entries
 * zero.
 **/
Matrix principal(Matrix matrix) {
    const std::size_t size = matrix.size();
    Matrix axes(size, std::vector<double>(size, 0.0));
    for (std::size_t each = 0; each < size; each++) {
        axes[each][each] = 1.0;
    }
    // the rotations close in quadratically, and a few sweeps are enough for any size met here
    constexpr int SWEEPS = 32;
    constexpr double SMALL = 1e-12;
    bool settled = false;
    for (int sweep = 0; sweep < SWEEPS && !settled; sweep++) {
        settled = true;
        for (std::size_t one = 0; one < size; one++) {
            for (std::size_t other = one + 1; other < size; other++) {
                const double between = matrix[one][other];
                if (std::fabs(between) <= SMALL * std::sqrt(std::fabs(matrix[one][one] * matrix[other][other]))) {
                    continue;
                }
                settled = false;
                const double ratio = (matrix[other][other] - matrix[one][one]) / (2.0 * between);
                const double tangent = (ratio < 0.0 ? -1.0 : 1.0) / (std::fabs(ratio) + std::sqrt((ratio * ratio) + 1.0));
                const double cosine = 1.0 / std::sqrt((tangent * tangent) + 1.0);
                const double sine = tangent * cosine;
                turnColumns(&matrix, one, other, cosine, sine);
                for (std::size_t column = 0; column < size; column++) {
                    const double first = matrix[one][column];
                    const double second = matrix[other][column];
                    matrix[one][column] = (cosine * first) - (sine * second);
                    matrix[other][column] = (sine * first) + (cosine * second);
                }
                turnColumns(&axes, one, other, cosine, sine);
            }
        }
    }
    std::vector<std::size_t> order(size);
    std::iota(order.begin(), order.end(), std::size_t{ 0 });
    std::ranges::stable_sort(order, [&matrix](std::size_t one, std::size_t other) { return matrix[one][one] > matrix[other][other]; });
    Matrix sorted(size, std::vector<double>(size, 0.0));
    for (std::size_t row = 0; row < size; row++) {
        for (std::size_t column = 0; column < size; column++) {
            sorted[row][column] = axes[row][order[column]];
        }
    }
    return sorted;
}

/**
 * The product of a matrix, or of its transpose, and another.
 **/
Matrix product(const Matrix& one, bool transposed, const Matrix& other) {
    const std::size_t rows = transposed ? one.front().size() : one.size();
    const std::size_t shared = transposed ? one.size() : one.front().size();
    Matrix made(rows, std::vector<double>(other.front().size(), 0.0));
    for (std::size_t row = 0; row < rows; row++) {
        for (std::size_t each = 0; each < shared; each++) {
            const double by = transposed ? one[each][row] : one[row][each];
            for (std::size_t column = 0; column < made[row].size(); column++) {
                made[row][column] += by * other[each][column];
            }
        }
    }
    return made;
}

/**
 * Directions made of others, each a column of a matrix that says how much of each of them it takes.
 **/
std::vector<Vector> combined(const std::vector<Vector>& directions, const Matrix& amounts) {
    std::vector<Vector> made(directions.size(), Vector(directions.front().size(), glm::vec3(0.0F)));
    for (std::size_t each = 0; each < made.size(); each++) {
        for (std::size_t from = 0; from < directions.size(); from++) {
            addTo(&made[each], directions[from], amounts[from][each]);
        }
    }
    return made;
}

/**
 * Take the last directions out while every frame stays within FITTED without them.
 *
 * @param along how far each frame goes along each direction
 * @param left what the directions do not hold of each frame, which gains what is taken out
 **/
void leaveOut(const Matrix& along, std::vector<Vector> left, std::vector<Vector>* directions) {
    while (!directions->empty()) {
        const std::size_t least = directions->size() - 1;
        for (std::size_t frame = 0; frame < left.size(); frame++) {
            addTo(&left[frame], directions->back(), along[frame][least]);
        }
        const bool needed = std::ranges::any_of(left, [](const Vector& frame) { return furthest(frame) > FITTED; });
        if (needed) {
            return;
        }
        directions->pop_back();
    }
}

/**
 * The shape of one side of a direction, as far as the motion follows it.
 *
 * @param amounts how far each frame goes to that side, and below 0 for the other side
 * @param dropped a side that moves nothing further than this is left out
 **/
std::optional<Fitted> sideOf(const Vector& direction, const std::vector<double>& amounts, float dropped) {
    const double most = std::ranges::max(amounts);
    if (static_cast<float>(most) * furthest(direction) <= dropped) {
        return std::nullopt;
    }
    Fitted shape{ .offsets = Vector(direction.size(), glm::vec3(0.0F)), .weights = {} };
    addTo(&shape.offsets, direction, most);
    shape.weights.reserve(amounts.size());
    for (const double amount : amounts) {
        shape.weights.push_back(static_cast<float>(std::max(amount, 0.0) / most));
    }
    return shape;
}

/**
 * One column of a matrix, each number times a factor.
 **/
std::vector<double> column(const Matrix& matrix, std::size_t at, double factor) {
    std::vector<double> made;
    made.reserve(matrix.size());
    for (const std::vector<double>& row : matrix) {
        made.push_back(row[at] * factor);
    }
    return made;
}

};  // namespace

/**
 **/
std::vector<Fitted> fit(std::vector<std::vector<glm::vec3>> frames, const Fitted::Allowed& allowed) {
    const auto allowedFor = [&allowed](std::size_t each) { return each < allowed.points ? allowed.point : allowed.normal; };
    for (Vector& frame : frames) {
        for (std::size_t each = 0; each < frame.size(); each++) {
            frame[each] /= allowedFor(each);
        }
    }

    std::vector<Vector> directions;
    Matrix along = span(&frames, &directions);
    if (directions.empty()) {
        return {};
    }
    // the directions found are square to each other, so the principal ones are found among them
    const Matrix axes = principal(product(along, true, along));
    along = product(along, false, axes);
    directions = combined(directions, axes);
    leaveOut(along, std::move(frames), &directions);

    std::vector<Fitted> made;
    const float dropped = DROPPED / static_cast<float>(2 * std::max<std::size_t>(directions.size(), 1));
    for (std::size_t direction = 0; direction < directions.size(); direction++) {
        for (const double side : { 1.0, -1.0 }) {
            Vector turned(directions[direction].size(), glm::vec3(0.0F));
            addTo(&turned, directions[direction], side);
            if (std::optional<Fitted> shape = sideOf(turned, column(along, direction, side), dropped)) {
                made.push_back(std::move(*shape));
            }
        }
    }
    for (Fitted& shape : made) {
        for (std::size_t each = 0; each < shape.offsets.size(); each++) {
            shape.offsets[each] *= allowedFor(each);
        }
    }
    return made;
}

};  // namespace v3d::editor::scene::exchange
