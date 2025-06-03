#pragma once
#include <string>

class Encryptor {
public:
    virtual ~Encryptor() = default;
    virtual std::string Encrypt(const std::string& input, const std::string& key) = 0;
    virtual std::string Decrypt(const std::string& input, const std::string& key) = 0;
};