// ScenarioMapper.h
// Author: Mashhood Ali
// Saves and loads simulation scenarios in scenarios.txt, using
// <fstream> (ifstream/ofstream). A scenario is a named set of settings
// (speed, star count, gravity, halo, preset). The file is plain text,
// one key=value line per setting, grouped under a [name] heading:
//   [Head-on Collision]
//   speed=1.0
//   starCount=100
//   gravity=1.0
//   halo=1
//   preset=0
// CRUD: Save creates or updates a scenario, Load reads one, Delete
// removes one, ListPresets lists the names. Wired to the + New, Save
// and preset buttons in the header bar.
#ifndef SCENARIO_MAPPER_H
#define SCENARIO_MAPPER_H

class ScenarioMapper
{
private:
    char fileName[64]; // usually "scenarios.txt"

    // Trim spaces from both ends of a line (in place).
    void Trim(char* line);

public:
    ScenarioMapper();
    ScenarioMapper(const char* file);

    // Create or update a scenario. Returns false if the file cannot
    // be written.
    bool Save(const char* name, float speed, int starCount,
              float gravity, bool halo, int preset);

    // Read a scenario into the outputs. Returns false if the name is
    // not in the file.
    bool Load(const char* name, float& speed, int& starCount,
              float& gravity, bool& halo, int& preset);

    // Remove a scenario. Returns false if the name is not in the file.
    bool Delete(const char* name);

    // Fill names[][32] with the scenario names, up to maxCount.
    // Returns how many names were found.
    int ListPresets(char names[][32], int maxCount);

    // True if a scenario with this name exists in the file.
    bool Exists(const char* name);
};

#endif
