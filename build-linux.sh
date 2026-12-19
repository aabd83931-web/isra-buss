#!/bin/sh
# Build Israa Bus on Linux/macOS.
#   ./build-linux.sh        -> builds ./israa_bus
#   ./build-linux.sh test   -> builds and runs the unit tests
set -e
cd "$(dirname "$0")"
CORE=$(find backend/src -name '*.cpp' ! -name main.cpp | sort)
FLAGS="-std=c++17 -O2 -Ibackend/include -pthread"
if [ "$1" = "test" ]; then
  g++ $FLAGS $CORE backend/tests/test_main.cpp -o israa_tests
  ./israa_tests
else
  g++ $FLAGS $CORE backend/src/main.cpp -o israa_bus
  echo "Build OK: ./israa_bus   (run: ./israa_bus 8080)"
fi
