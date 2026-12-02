#include "Hello.h"

#include <iostream>

namespace common
{

void PrintHello(const char* programName)
{
    std::cout << "Hello from " << programName << '\n';
}

} // namespace common
