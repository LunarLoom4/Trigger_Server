#pragma once

#include "types.h"

#include <limits>
#include <random>


const int NUM_STOCKS = 3;
const int NUM_USERS = 3;
const int HIGHEST_PRICE = 20;


// Generates random inputs for the TriggerEngine. The same Seed always gives the same inputs.
class RandomInputs {
public:
    explicit RandomInputs(unsigned int seed) : generator(seed) {}

    // Returns a random number from 'low' to 'high', including both.
    int number_between(int low, int high) {
        std::uniform_int_distribution<int> distribution(low, high);
        return distribution(generator);
    }

    // Returns true in about 'percent' out of 100 calls.
    bool happens(int percent) {
        return number_between(1, 100) <= percent;
    }

    // Returns a random item from the list.
    int one_of(const std::vector<int>& items) {
        return items[number_between(0, static_cast<int>(items.size()) - 1)];
    }

    // Returns a valid Stock ID in most calls.
    // In about 2% of the calls, returns one of: -1, NUM_STOCKS, SMALLEST_INT, BIGGEST_INT.
    int stock_id() {
        if (happens(2)) {
            const std::vector<int> items = {-1, NUM_STOCKS, SMALLEST_INT, BIGGEST_INT};
            return one_of(items);
        }

        return number_between(0, NUM_STOCKS - 1);
    }

    // Returns a Price from 1 to HIGHEST_PRICE in most calls.
    // In about 2% of the calls, returns one of: -1, 0, SMALLEST_INT, BIGGEST_INT.
    int price() {
        if (happens(2)) {
            const std::vector<int> items = {-1, 0, SMALLEST_INT, BIGGEST_INT};
            return one_of(items);
        }

        return number_between(1, HIGHEST_PRICE);
    }

    // Returns a User ID from 1 to NUM_USERS.
    int user_id() {
        return number_between(1, NUM_USERS);
    }

    // Returns a Condition with a random Stock, Price Level and Direction.
    Condition condition() {
        Condition condition;
        condition.stock_id = stock_id();
        condition.price_level = price();
        condition.is_below = number_between(1, 2) == 1;

        return condition;
    }

    // Returns 1 to 4 Conditions, or none in about 2% of the calls.
    std::vector<Condition> conditions() {
        std::vector<Condition> conditions_vec{};

        if (happens(2)) {
            return conditions_vec;
        }

        int num_conditions = number_between(1, 4);
        for (int i = 0; i < num_conditions; ++i) {
            conditions_vec.push_back(condition());
        }

        return conditions_vec;
    }

    // Returns the ID of one of the Instructions in most calls.
    // In about 2% of the calls, or if there are no Instructions yet, returns one of: -1, num_instructions, SMALLEST_INT, BIGGEST_INT.
    int instruction_id(int num_instructions) {
        if (num_instructions == 0 || happens(2)) {
            const std::vector<int> items = {-1, num_instructions, SMALLEST_INT, BIGGEST_INT};
            return one_of(items);
        }

        return number_between(0, num_instructions - 1);
    }

private:
    const int SMALLEST_INT = std::numeric_limits<int>::min();
    const int BIGGEST_INT = std::numeric_limits<int>::max();

    std::mt19937 generator;
};
