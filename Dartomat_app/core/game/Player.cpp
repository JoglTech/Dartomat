#include "core/game/Player.h"

#include <utility>

namespace dartomat::core {

Player::Player(int id, std::string name)
    : mId(id)
    , mName(std::move(name))
    , mScore(0)
{
}

int Player::getId() const
{
    return mId;
}

const std::string &Player::getName() const
{
    return mName;
}

int Player::getScore() const
{
    return mScore;
}

void Player::setScore(int score)
{
    mScore = score;
}

const std::vector<Dart> &Player::getCurrentLegThrows() const
{
    return mCurrentLegThrows;
}

void Player::recordThrow(const Dart &dart)
{
    mCurrentLegThrows.push_back(dart);
}

void Player::undoLastThrow()
{
    if (!mCurrentLegThrows.empty()) {
        mCurrentLegThrows.pop_back();
    }
}

void Player::resetForNewLeg()
{
    mCurrentLegThrows.clear();
}

} // namespace dartomat::core