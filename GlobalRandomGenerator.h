#ifndef GLOBALRANDOMGENERATOR_H
#define GLOBALRANDOMGENERATOR_H
#include <cstdlib>
#include <iostream>
#include <random>

/// The course's shared random generator: seeded from the CUSTOM_SEED environment variable when it
/// is set (to replay a game), otherwise from std::random_device.
class GlobalRandomGenerator {
   public:
    static std::mt19937& getInstance() {
        static std::mt19937 generator(getSeedFromEnvironment());
        return generator;
    }

    static void setSeed(unsigned int seed) { getInstance().seed(seed); }

   private:
    static unsigned int getSeedFromEnvironment() {
        const char* seedStr = std::getenv("CUSTOM_SEED");
        if (seedStr != nullptr) {
            try {
                return static_cast<unsigned int>(std::stoi(seedStr));
            } catch (const std::exception& e) {
                std::cerr << "Failed to parse CUSTOM_SEED: " << e.what() << '\n';
                std::cerr << "Using std::random_device{}() instead." << '\n';
            }
        }

        return std::random_device{}();
    }
};

#endif  // GLOBALRANDOMGENERATOR_H
