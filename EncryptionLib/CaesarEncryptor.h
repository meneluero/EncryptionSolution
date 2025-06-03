#pragma once
#include "Encryptor.h"

class CaesarEncryptor : public Encryptor {
public:
    std::string Encrypt(const std::string& input, const std::string& key) override;
    std::string Decrypt(const std::string& input, const std::string& key) override;
};