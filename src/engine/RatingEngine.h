/**
 * @file RatingEngine.h
 * @brief Computes mechanic ratings from reviews.
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */
#pragma once

#include "DatabaseManager.h"
#include "Records.h"

/// @brief Mechanic identifier used by rating calculations.
using MechanicID = int64_t;

/// @brief Calculates mechanic scores using review data.
/// @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
class RatingEngine {
    private:
        DatabaseManager& db;        ///< Shared DB instance.
    public:
        /// @brief Construct the rating engine.
        /// @param db Shared DB reference.
        RatingEngine(DatabaseManager& db);

        /// @brief Compute rounded rating score for a mechanic.
        /// @param id Mechanic identifier.
        /// @return Integer rating score.
        int compute(MechanicID id);

        /// @brief Get score (0.0-5.0) for a mechanic.
        /// @param id Mechanic identifier.
        /// @return Mechanic score as a double.
        double getechanicScore(MechanicID id);
};
