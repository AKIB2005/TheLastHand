#include "game_data.hpp"
#include "game_state.hpp"

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void Check(bool cond, const char* expr, int line) {
    if (!cond) {
        throw std::runtime_error(
            std::string("smoke_test failed at line ") + std::to_string(line) + ": " + expr);
    }
}

#define CHECK(expr) Check((expr), #expr, __LINE__)

}  // namespace

int main() {
    try {
        std::vector<std::string> errors;
        GameData data = LoadGameData("data", errors);
        for (const std::string& err : errors) {
            std::cerr << "data error: " << err << "\n";
        }
        CHECK(errors.empty());
        CHECK(!data.runs.empty());

        GameState state(data, data.runs[0], 0);
        CHECK(state.phase == Phase::Ready);
    } catch (const std::exception& ex) {
        std::cerr << ex.what() << "\n";
        return 1;
    }
    return 0;
}
