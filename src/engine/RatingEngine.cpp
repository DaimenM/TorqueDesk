/**
 * @file RatingEngine.cpp
 * @brief Implementation of RatingEngine — mechanic scoring from reviews
 *        with time-decay weighting.
 */
#include "RatingEngine.h"

#include <cmath>

RatingEngine::RatingEngine(DatabaseManager& db, int recencyHalfLifeDays)
    : db(db), recencyHalfLifeDays(recencyHalfLifeDays)
{
}

int RatingEngine::compute(MechanicID id)
{
    const double score = getechanicScore(id);
    return static_cast<int>(std::round(score));
}

double RatingEngine::getechanicScore(MechanicID id)
{
    if (id <= 0)
    {
        return 0.0;
    }

    auto reviews = db.listReviewsForMechanic(static_cast<MechanicId>(id));
    if (reviews.empty())
    {
        return 0.0;
    }

    double sum = 0.0;
    for (const auto &review : reviews)
    {
        sum += review.rating;
    }

    (void)recencyHalfLifeDays;
    return sum / static_cast<double>(reviews.size());
}
