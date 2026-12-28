#include "standalones.h"

#ifdef _WIN32
    #include <windows.h>
    #include <iostream>
#endif

std::optional<std::string> hashes::getFileHash(const fs::path& file)
{
    std::ifstream binaryOpen(file, std::ios::binary);
    if (!binaryOpen.is_open())
        return std::nullopt;

    SHA256 pHash;
    constexpr int bufferSize = 64 * 1024;
    char binBuffer[bufferSize];
    while (binaryOpen)
    {
        binaryOpen.read(binBuffer, sizeof binBuffer);
        pHash.add(binBuffer, binaryOpen.gcount());
    }

    if (binaryOpen.bad())
        return std::nullopt;


    std::string rHash = pHash.getHash();

    return rHash;
}

std::string hashes::getMachineHash()
{
    auto o_id = os::getMachineId();
    if (o_id.has_value())
    {
        SHA256 m_hash;
        return m_hash(o_id.value());
        //return m_hash;
    }
    else
        return "System unknown!";

}

std::optional<std::string> os::getMachineId()
{
#ifdef _WIN32
    char value[64];
    DWORD   size = sizeof(value);
    LONG    res = RegGetValueA
        (
         HKEY_LOCAL_MACHINE,
         "SOFTWARE\\Microsoft\\Cryptography",
         "MachineGuid",
         RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, NULL, value, &size
         );
    if (res == 0)
    {
        if (value.empty())
        {
            std::string id = value;
            return id;
        }
    }

#elif defined(__linux__)
    std::ifstream f("/etc/machine-id");
    if (!f.is_open())
    {
        f.open("/var/lib/dbus/machine-id");
    }
    std::string id;
    std::getline(f, id);
    if (!id.empty())
        return id;
#endif
    return std::nullopt;
}

