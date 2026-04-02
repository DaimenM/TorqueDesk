/**
 * @file DefaultCustomerValidator.h
 * @brief Production implementation of CustomerValidator with basic rules.
 */
#pragma once
#include <regex>
#include <iostream>
#include <cmath>

#include "CustomerService.h"

/// @brief Default (production) implementation of the CustomerValidator interface.
class DefaultCustomerValidator : public CustomerValidator
{
public:
    /// @brief Name and email must be non-empty.
    bool validateCustomerProfile(const CustomerCreate &profile) override
    {
        return validateName(profile.fullName) &&
               validateEmail(profile.email) &&
               validatePhoneNumber(profile.phone) &&
               profile.passwordHash.length() >= 8;
    }

    /// @brief VIN, make, model non-empty; year positive.
    bool validateVehicle(const VehicleCreate &vehicle) override
    {
        return vehicle.vin.length() == 17 && !vehicle.make.empty() && !vehicle.model.empty() && vehicle.year > 0;
    }

    /// @brief Description non-empty, severity 1–5.
    bool validateSymptomForm(const SymptomFormCreate &form) override
    {
        return !form.description.empty() && form.severity >= 1 && form.severity <= 5;
    }

    /// @brief Rating must be a whole number from 1 to 5.
    bool validateReview(const ReviewCreate &review) override
    {
        if (review.rating < 1.0 || review.rating > 5.0)
            return false;
        return std::fabs(review.rating - std::round(review.rating)) < 1e-9;
    }

    /// @brief All foreign-key IDs must be positive.
    bool validateAppointment(const AppointmentCreate &appointment) override
    {
        return appointment.customerId > 0 && appointment.mechanicId > 0 && appointment.formId > 0 && appointment.vehicleId > 0;
    }

    /*======== Helper Functions ===========*/

    bool validateName(std::string name)
    {
        for (unsigned char c : name)
        {
            if (!std::isalpha(c) && c != ' ')
            {
                std::cout << "Invalid character in name: " << c << std::endl;
                return false;
            }
        }
        return true;
    }
    bool validateEmail(std::string email)
    {
        if (email.find("@") != std::string::npos && email.find(".") != std::string::npos)
            return true;
        std::cout << "Invalid email format: " << email << std::endl;
        return false;
    }

    bool validatePhoneNumber(std::string number)
    {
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

    } // I assume the phone number will be inputted with dashes --Daimen
};
