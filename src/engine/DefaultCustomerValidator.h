/**
 * @file DefaultCustomerValidator.h
 * @brief Production implementation of CustomerValidator with basic rules.
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */
#pragma once
#include <regex>
#include <iostream>
#include <cmath>

#include "CustomerService.h"

/// @brief Default (production) implementation of the CustomerValidator interface.
/// @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
class DefaultCustomerValidator : public CustomerValidator
{
public:
    /// @brief Name and email must be non-empty.
    /// @param profile Customer profile payload.
    /// @return True when profile fields satisfy basic rules.
    bool validateCustomerProfile(const CustomerCreate &profile) override
    {
        // run all profile checks in one pass
        return validateName(profile.fullName) &&
               validateEmail(profile.email) &&
               validatePhoneNumber(profile.phone) &&
               profile.passwordHash.length() >= 8;
    }

    /// @brief VIN, make, model non-empty; year positive.
    /// @param vehicle Vehicle payload.
    /// @return True when vehicle fields satisfy basic rules.
    bool validateVehicle(const VehicleCreate &vehicle) override
    {
        return vehicle.vin.length() == 17 && !vehicle.make.empty() && !vehicle.model.empty() && vehicle.year > 0;
    }

    /// @brief Description non-empty, severity 1–5.
    /// @param form Symptom form payload.
    /// @return True when symptom form fields satisfy basic rules.
    bool validateSymptomForm(const SymptomFormCreate &form) override
    {
        return !form.description.empty() && form.severity >= 1 && form.severity <= 5;
    }

    /// @brief Rating must be a whole number from 1 to 5.
    /// @param review Review payload.
    /// @return True when review fields satisfy basic rules.
    bool validateReview(const ReviewCreate &review) override
    {
        if (review.rating < 1.0 || review.rating > 5.0)
            return false;
        // ratings are stored as integer-style values only
        return std::fabs(review.rating - std::round(review.rating)) < 1e-9;
    }

    /// @brief All foreign-key IDs must be positive.
    /// @param appointment Appointment payload.
    /// @return True when appointment ids satisfy basic rules.
    bool validateAppointment(const AppointmentCreate &appointment) override
    {
        return appointment.customerId > 0 && appointment.mechanicId > 0 && appointment.formId > 0 && appointment.vehicleId > 0;
    }

    // helper checks

    /// @brief Validate that a name contains letters and spaces only.
    /// @param name Name to validate.
    /// @return True when the name format is acceptable.
    bool validateName(std::string name)
    {
        for (unsigned char c : name)
        {
            // reject punctuation and digits in display names
            if (!std::isalpha(c) && c != ' ')
            {
                std::cout << "Invalid character in name: " << c << std::endl;
                return false;
            }
        }
        return true;
    }

    /// @brief Validate a minimal email shape.
    /// @param email Email to validate.
    /// @return True when the email includes '@' and '.'.
    bool validateEmail(std::string email)
    {
        // lightweight check for basic email shape
        if (email.find("@") != std::string::npos && email.find(".") != std::string::npos)
            return true;
        std::cout << "Invalid email format: " << email << std::endl;
        return false;
    }

    /// @brief Validate phone number format as XXX-XXX-XXXX.
    /// @param number Phone number to validate.
    /// @return True when phone number matches the expected pattern.
    bool validatePhoneNumber(std::string number)
    {
        // require dashed format for now
        const std::regex pattern("\\d{3}-\\d{3}-\\d{4}");
        if (std::regex_match(number, pattern))
        {
            return true;
        }
        else
        {
            std::cout << "Invalid phone number format: " << number << std::endl;
            return false;
        }

    }
};
