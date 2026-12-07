// ScenarioMapper.cpp
// Author: Mashhood Ali
#include "ScenarioMapper.h"
#include <fstream>
#include <cstring>
#include <cstdio>

using namespace std;

ScenarioMapper::ScenarioMapper()
{
    strcpy(fileName, "scenarios.txt");
}

ScenarioMapper::ScenarioMapper(const char* file)
{
    int i = 0;
    while (file[i] != '\0' && i < 63)
    {
        fileName[i] = file[i];
        i++;
    }
    fileName[i] = '\0';
}

void ScenarioMapper::Trim(char* line)
{
    // Trim leading spaces.
    int start = 0;
    while (line[start] == ' ' || line[start] == '\t' || line[start] == '\r')
    {
        start++;
    }
    if (start > 0)
    {
        int j = 0;
        while (line[start + j] != '\0')
        {
            line[j] = line[start + j];
            j++;
        }
        line[j] = '\0';
    }
    // Trim trailing spaces.
    int len = (int)strlen(line);
    while (len > 0 && (line[len - 1] == ' ' || line[len - 1] == '\t' ||
                       line[len - 1] == '\r' || line[len - 1] == '\n'))
    {
        len--;
        line[len] = '\0';
    }
}

bool ScenarioMapper::Save(const char* name, float speed, int starCount,
                          float gravity, bool halo, int preset)
{
    // Read the whole file, keeping every section except the one we
    // are replacing, then write it all back with the new section.
    // (Rewriting the file is simpler than editing it in place, and
    // the file is tiny.)
    char names[32][32];
    int count = ListPresets(names, 32);
    // Remember the settings of the other scenarios so we can rewrite them.
    float speeds[32];
    int starCounts[32];
    float gravities[32];
    bool halos[32];
    int presets[32];
    for (int i = 0; i < count; i++)
    {
        Load(names[i], speeds[i], starCounts[i], gravities[i], halos[i], presets[i]);
    }
    ofstream out(fileName);
    if (!out.is_open())
    {
        return false;
    }
    for (int i = 0; i < count; i++)
    {
        if (strcmp(names[i], name) == 0)
        {
            continue; // the old copy of this scenario: replaced below
        }
        out << "[" << names[i] << "]\n";
        out << "speed=" << speeds[i] << "\n";
        out << "starCount=" << starCounts[i] << "\n";
        out << "gravity=" << gravities[i] << "\n";
        out << "halo=" << (halos[i] ? 1 : 0) << "\n";
        out << "preset=" << presets[i] << "\n";
        out << "\n";
    }
    out << "[" << name << "]\n";
    out << "speed=" << speed << "\n";
    out << "starCount=" << starCount << "\n";
    out << "gravity=" << gravity << "\n";
    out << "halo=" << (halo ? 1 : 0) << "\n";
    out << "preset=" << preset << "\n";
    out << "\n";
    out.close();
    return true;
}

bool ScenarioMapper::Load(const char* name, float& speed, int& starCount,
                          float& gravity, bool& halo, int& preset)
{
    ifstream in(fileName);
    if (!in.is_open())
    {
        return false;
    }
    bool inSection = false;
    bool found = false;
    char line[256];
    while (in.getline(line, 256))
    {
        Trim(line);
        if (line[0] == '\0')
        {
            continue;
        }
        if (line[0] == '[')
        {
            // A heading: [name]. Is this the section we want?
            char heading[64];
            int i = 0;
            while (line[1 + i] != ']' && line[1 + i] != '\0' && i < 63)
            {
                heading[i] = line[1 + i];
                i++;
            }
            heading[i] = '\0';
            inSection = (strcmp(heading, name) == 0);
            if (inSection)
            {
                found = true;
            }
            continue;
        }
        if (!inSection)
        {
            continue;
        }
        // key=value
        char* eq = strchr(line, '=');
        if (eq == NULL)
        {
            continue;
        }
        *eq = '\0';
        const char* key = line;
        const char* value = eq + 1;
        if (strcmp(key, "speed") == 0)
        {
            speed = (float)atof(value);
        }
        else if (strcmp(key, "starCount") == 0)
        {
            starCount = atoi(value);
        }
        else if (strcmp(key, "gravity") == 0)
        {
            gravity = (float)atof(value);
        }
        else if (strcmp(key, "halo") == 0)
        {
            halo = (atoi(value) != 0);
        }
        else if (strcmp(key, "preset") == 0)
        {
            preset = atoi(value);
        }
    }
    in.close();
    return found;
}

bool ScenarioMapper::Delete(const char* name)
{
    if (!Exists(name))
    {
        return false;
    }
    // Rewrite the file without this scenario (same trick as Save).
    char names[32][32];
    int count = ListPresets(names, 32);
    float speeds[32];
    int starCounts[32];
    float gravities[32];
    bool halos[32];
    int presets[32];
    for (int i = 0; i < count; i++)
    {
        Load(names[i], speeds[i], starCounts[i], gravities[i], halos[i], presets[i]);
    }
    ofstream out(fileName);
    if (!out.is_open())
    {
        return false;
    }
    for (int i = 0; i < count; i++)
    {
        if (strcmp(names[i], name) == 0)
        {
            continue;
        }
        out << "[" << names[i] << "]\n";
        out << "speed=" << speeds[i] << "\n";
        out << "starCount=" << starCounts[i] << "\n";
        out << "gravity=" << gravities[i] << "\n";
        out << "halo=" << (halos[i] ? 1 : 0) << "\n";
        out << "preset=" << presets[i] << "\n";
        out << "\n";
    }
    out.close();
    return true;
}

int ScenarioMapper::ListPresets(char names[][32], int maxCount)
{
    ifstream in(fileName);
    if (!in.is_open())
    {
        return 0;
    }
    int count = 0;
    char line[256];
    while (in.getline(line, 256) && count < maxCount)
    {
        Trim(line);
        if (line[0] == '[')
        {
            int i = 0;
            while (line[1 + i] != ']' && line[1 + i] != '\0' && i < 31)
            {
                names[count][i] = line[1 + i];
                i++;
            }
            names[count][i] = '\0';
            count++;
        }
    }
    in.close();
    return count;
}

bool ScenarioMapper::Exists(const char* name)
{
    char names[32][32];
    int count = ListPresets(names, 32);
    for (int i = 0; i < count; i++)
    {
        if (strcmp(names[i], name) == 0)
        {
            return true;
        }
    }
    return false;
}
