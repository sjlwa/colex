#include "colex/cli/arguments.hpp"
#include "colex/utils/logging.hpp"

int main(int argc, char** argv) {
    colex::utils::init_logging();
    return colex::cli::run(argc, argv);
}
