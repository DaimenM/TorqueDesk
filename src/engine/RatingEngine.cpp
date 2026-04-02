/**
 * @file RatingEngine.cpp
 * @brief Implementation of RatingEngine — mechanic scoring from reviews.
 */
#include "RatingEngine.h"

#include <cmath>

RatingEngine::RatingEngine(DatabaseManager& db)
    : db(db)
{
}

int RatingEngine::compute(MechanicID id)
{
    // convert double score to nearest integer for ui and summaries
    const double score = getechanicScore(id);
    return static_cast<int>(std::round(score));
}

double RatingEngine::getechanicScore(MechanicID id)
{
    // invalid ids return no score
    if (id <= 0)
    {
        return 0.0;
    }

    auto reviews = db.listReviewsForMechanic(static_cast<MechanicId>(id));
    // no reviews means no rating yet
    if (reviews.empty())
    {
        return 0.0;
    }

    // current implementation uses a plain average
    double sum = 0.0;
    for (const auto &review : reviews)
    {
        sum += review.rating;
    }

    return sum / static_cast<double>(reviews.size());
}
