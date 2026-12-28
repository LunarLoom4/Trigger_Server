#pragma once

#include <cmath>
#include <random>
#include <vector>

#include "types.h"


const int NUM_STOCKS = 500;

// Defining one change of the Price of a Stock.
struct PriceChange {
    int stock_id;
    int new_price;
};


// Generates a realistic Market: 500 Stocks whose Prices move in small steps.
class RandomMarket {
private:
    std::mt19937 generator;
    std::vector<int> opening_prices;    // Position = Stock ID.
    std::vector<int> latest_prices;     // Position = Stock ID.

    std::discrete_distribution<int> stock_picker;

    int number_between(int low, int high) {
        std::uniform_int_distribution<int> distribution(low, high);
        return distribution(generator);
    }

    // Moves a Price up or down by at most 'max_move' hundredths of a percent.
    int move_price(int price, int max_move) {
        double move = number_between(-max_move, max_move) / 10000.0;
        return static_cast<int>(std::lround(price * (1.0 + move)));
    }

public:
    explicit RandomMarket(unsigned int seed) : generator(seed) {
        // Every Stock opens between 100 and 3,000 rupees.
        for (int i = 0; i < NUM_STOCKS; ++i) {
            opening_prices.push_back(number_between(100'00, 3000'00));
        }
        latest_prices = opening_prices;

        // Different stocks have different popularities and so are traded in different numbers.
        std::vector<double> weights_for_each_stock;
        weights_for_each_stock.reserve(NUM_STOCKS);

        for (int i = 0; i < NUM_STOCKS; ++i) {
            weights_for_each_stock.push_back( 1.0 / (i + 1) );
        }

        stock_picker = std::discrete_distribution<int>(weights_for_each_stock.begin(), weights_for_each_stock.end());
    }

    const std::vector<int>& get_opening_prices() const {
        return opening_prices;
    }

    // Returns 1 to 3 Conditions, with Price Levels up to 5% away from the Opening Price.
    std::vector<Condition> conditions() {
        std::vector<Condition> conditions{};

        int num_conditions = number_between(1, 3);
        for (int i = 0; i < num_conditions; ++i) {
            Condition condition;
            condition.stock_id = stock_picker(generator);
            condition.price_level = move_price(opening_prices[condition.stock_id], 500);
            condition.is_below = number_between(1, 2) == 1;
            conditions.push_back(condition);
        }

        return conditions;
    }

    // Moves the Price of a random Stock by at most 0.1%.
    PriceChange price_change() {
        int stock_id = stock_picker(generator);
        latest_prices[stock_id] = move_price(latest_prices[stock_id], 10);
        return PriceChange{stock_id, latest_prices[stock_id]};
    }
};
