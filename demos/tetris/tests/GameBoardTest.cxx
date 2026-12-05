/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <demos/tetris/src/GameBoard.h>
#include <demos/tetris/src/Piece.h>
#include <demos/tetris/src/Tetrad.h>

#include <vector>

#include <boost/test/unit_test.hpp>
#include <boost/make_shared.hpp>

namespace {

/**
 * A one cell shape, so that a test can put exactly one block where it needs it. A
 * rotation of a single cell normalises back to the same layout, so the board's random
 * initial rotation does not change where it lands.
 **/
Tetrad::ShapeInfo dot() {
    Tetrad::ShapeInfo shape;
    for (unsigned int i = 0; i < 4; i++) {
        for (unsigned int j = 0; j < 4; j++) {
            shape.layout_[i][j] = 0;
        }
    }
    shape.layout_[0][0] = 1;
    shape.color_ = "red";
    return shape;
}

/**
 * A 2x1 horizontal bar, for the cases that need a shape wider than one cell.
 **/
Tetrad::ShapeInfo bar() {
    Tetrad::ShapeInfo shape = dot();
    shape.layout_[0][1] = 1;
    shape.color_ = "blue";
    return shape;
}

boost::shared_ptr<GameBoard> board() {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    boost::shared_ptr<GameBoard> game = boost::make_shared<GameBoard>(logger, 1);
    std::vector<Tetrad::ShapeInfo> shapes;
    shapes.push_back(dot());
    game->load(shapes);
    return game;
}

BOOST_AUTO_TEST_CASE(gameboard_fits_test) {
    const boost::shared_ptr<GameBoard> game = board();
    const Tetrad piece(bar());

    BOOST_CHECK_EQUAL(game->fits(piece, glm::ivec2(0, 0)), true);
    // hard against either wall is still inside it
    BOOST_CHECK_EQUAL(game->fits(piece, glm::ivec2(static_cast<int>(game->columns()) - 2, 0)), true);
    // one cell further is not
    BOOST_CHECK_EQUAL(game->fits(piece, glm::ivec2(static_cast<int>(game->columns()) - 1, 0)), false);
    BOOST_CHECK_EQUAL(game->fits(piece, glm::ivec2(-1, 0)), false);
    // the floor
    BOOST_CHECK_EQUAL(game->fits(piece, glm::ivec2(0, static_cast<int>(game->rows()) - 1)), true);
    BOOST_CHECK_EQUAL(game->fits(piece, glm::ivec2(0, static_cast<int>(game->rows()))), false);

    // a block already on the board, which the two cell bar overlaps from either side
    game->piece(4, 5, Piece(Piece::COLOR_GREEN));
    BOOST_CHECK_EQUAL(game->fits(piece, glm::ivec2(2, 5)), true);
    BOOST_CHECK_EQUAL(game->fits(piece, glm::ivec2(3, 5)), false);
    BOOST_CHECK_EQUAL(game->fits(piece, glm::ivec2(4, 5)), false);
    // the row below it is still clear
    BOOST_CHECK_EQUAL(game->fits(piece, glm::ivec2(3, 6)), true);

    // an uninitialized tetrad is nowhere
    BOOST_CHECK_EQUAL(game->fits(Tetrad(), glm::ivec2(0, 0)), false);
}

BOOST_AUTO_TEST_CASE(gameboard_row_clear_test) {
    const boost::shared_ptr<GameBoard> game = board();
    const unsigned int bottom = game->rows() - 1;
    const unsigned int last = game->columns() - 1;

    // every cell of the bottom row but the last, and one block floating above so the shift
    // down after the clear has something to move. It goes in a different column from the
    // gap, or it would catch the falling piece before it reached the floor
    for (unsigned int column = 0; column < last; column++) {
        game->piece(column, bottom, Piece(Piece::COLOR_GREEN));
    }
    game->piece(0, bottom - 2, Piece(Piece::COLOR_PURPLE));

    // spawn, then steer the one cell piece over the gap and let it fall into it
    game->update(0.0F);
    game->currentTetrad().position(Tetrad::PositionType(last, 0));
    for (unsigned int i = 0; i < 64 && game->score() == 0; i++) {
        game->update(1.0F);
    }

    BOOST_CHECK_EQUAL(game->score(), 100U);
    // the completed row is gone rather than merely emptied, so what was two rows above the
    // gap is now one row above the floor
    BOOST_CHECK(game->piece(0, bottom).color() == Piece::COLOR_EMPTY);
    BOOST_CHECK(game->piece(0, bottom - 1).color() == Piece::COLOR_PURPLE);
    BOOST_CHECK_EQUAL(game->over(), false);
}

BOOST_AUTO_TEST_CASE(gameboard_incomplete_row_test) {
    const boost::shared_ptr<GameBoard> game = board();
    const unsigned int bottom = game->rows() - 1;

    // one short of a full row: nothing clears, and the block that lands stays put
    for (unsigned int column = 0; column + 2 < game->columns(); column++) {
        game->piece(column, bottom, Piece(Piece::COLOR_GREEN));
    }

    game->update(0.0F);
    game->currentTetrad().position(Tetrad::PositionType(game->columns() - 1, 0));
    for (unsigned int i = 0; i < 64; i++) {
        game->update(1.0F);
    }

    BOOST_CHECK_EQUAL(game->score(), 0U);
    BOOST_CHECK(game->piece(0, bottom).color() == Piece::COLOR_GREEN);
}

BOOST_AUTO_TEST_CASE(gameboard_game_over_test) {
    const boost::shared_ptr<GameBoard> game = board();

    // the whole well full, so the next spawn has nowhere to go
    for (unsigned int row = 0; row < game->rows(); row++) {
        for (unsigned int column = 0; column < game->columns(); column++) {
            game->piece(column, row, Piece(Piece::COLOR_GREEN));
        }
    }

    game->update(0.0F);
    BOOST_CHECK_EQUAL(game->over(), true);

    // a game that is over does not keep running
    const unsigned int score = game->score();
    game->update(10.0F);
    BOOST_CHECK_EQUAL(game->score(), score);
}

BOOST_AUTO_TEST_CASE(gameboard_load_test) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    GameBoard game(logger, 1);

    BOOST_CHECK_EQUAL(game.load(std::vector<Tetrad::ShapeInfo>()), false);

    // a shape sitting away from the corner is normalised on the way in, so that it reaches
    // the left wall before its first rotation rather than after it
    Tetrad::ShapeInfo offset = dot();
    offset.layout_[0][0] = 0;
    offset.layout_[2][2] = 1;
    std::vector<Tetrad::ShapeInfo> shapes;
    shapes.push_back(offset);
    BOOST_REQUIRE_EQUAL(game.load(shapes), true);

    game.update(0.0F);
    BOOST_CHECK_EQUAL(game.currentTetrad().shape().layout_[0][0], 1);
}

/**
 * The fall rate is a duration rather than a number of steps, so a second of simulated time
 * drops a tetrad the same distance however that second is divided up.
 **/
BOOST_AUTO_TEST_CASE(gameboard_fall_rate_is_a_duration_test) {
    const boost::shared_ptr<GameBoard> coarse = board();
    const boost::shared_ptr<GameBoard> fine = board();

    coarse->update(0.0F);
    fine->update(0.0F);
    coarse->currentTetrad().position(Tetrad::PositionType(0, 0));
    fine->currentTetrad().position(Tetrad::PositionType(0, 0));

    // four seconds, at 60 Hz and at 240 Hz
    for (unsigned int i = 0; i < 240; i++) {
        coarse->update(1.0F / 60.0F);
    }
    for (unsigned int i = 0; i < 960; i++) {
        fine->update(1.0F / 240.0F);
    }

    BOOST_CHECK_EQUAL(coarse->currentTetrad().position().second,
                      fine->currentTetrad().position().second);
    // it actually fell, so the comparison is not between two pieces sitting at the top
    BOOST_CHECK_GT(coarse->currentTetrad().position().second, 0);
}

/**
 * Dropping toggles fast fall, and a held key's repeats leave it as the first press set it,
 * rather than flicking it on and off at the repeat rate.
 **/
BOOST_AUTO_TEST_CASE(gameboard_a_held_drop_does_not_flick_test) {
    const boost::shared_ptr<GameBoard> game = board();
    BOOST_CHECK(game->dropTetrad());
    BOOST_CHECK(game->dropTetrad(true));
    BOOST_CHECK(game->dropTetrad(true));
    BOOST_CHECK(!game->dropTetrad());
}

/**
 * Two boards given one seed draw the same pieces in the same orientations, and a third given
 * another seed draws others. A board that drew from the process's rand() could not be given a
 * seed at all.
 **/
BOOST_AUTO_TEST_CASE(gameboard_a_seed_decides_the_pieces_test) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    const std::vector<Tetrad::ShapeInfo> shapes{ dot(), bar() };
    GameBoard first(logger, 7);
    GameBoard second(logger, 7);
    GameBoard other(logger, 8);
    BOOST_REQUIRE(first.load(shapes));
    BOOST_REQUIRE(second.load(shapes));
    BOOST_REQUIRE(other.load(shapes));

    bool differs = false;
    for (int draw = 0; draw < 32; ++draw) {
        const Tetrad mine = first.randomTetrad();
        const Tetrad same = second.randomTetrad();
        const Tetrad others = other.randomTetrad();
        BOOST_TEST(mine.shape().color_ == same.shape().color_);
        BOOST_TEST(mine.orientation() == same.orientation());
        differs = differs || mine.shape().color_ != others.shape().color_ || mine.orientation() != others.orientation();
    }
    BOOST_TEST(differs);
}

};  // namespace
