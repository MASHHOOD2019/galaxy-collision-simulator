// SimulationException.h
// Author: Mashhood Ali
// The project's own exception class. When something goes wrong that
// the app can recover from (too many galaxies, a bad slider value, a
// corrupt settings file), the code throws a SimulationException with
// a plain message. main() catches it and shows a red banner at the
// top of the screen for 4 seconds instead of crashing. The message
// is a fixed char buffer (256), no std::string, so it stays viva-safe.
#ifndef SIMULATION_EXCEPTION_H
#define SIMULATION_EXCEPTION_H

#include <exception>

class SimulationException : public std::exception
{
private:
    char message[256]; // the human-readable reason

public:
    SimulationException();
    SimulationException(const char* msg);

    // std::exception's what(): returns the message.
    const char* what() const throw();
};

#endif
