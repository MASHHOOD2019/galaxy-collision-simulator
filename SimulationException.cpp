// SimulationException.cpp
// Author: Mashhood Ali
#include "SimulationException.h"
#include <cstring>

SimulationException::SimulationException()
{
    message[0] = '\0';
}

SimulationException::SimulationException(const char* msg)
{
    // Copy safely: never write past the end of the buffer.
    int i = 0;
    while (msg[i] != '\0' && i < 255)
    {
        message[i] = msg[i];
        i++;
    }
    message[i] = '\0';
}

const char* SimulationException::what() const throw()
{
    return message;
}
