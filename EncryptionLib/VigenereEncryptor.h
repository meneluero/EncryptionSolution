#pragma once
#include "Encryptor.h"
#include <string>

class VigenereEncryptor : public Encryptor {
public:
    std::string Encrypt(const std::string& input, const std::string& key) override;
    std::string Decrypt(const std::string& input, const std::string& key) override;

private:
    std::string PrepareKey(const std::string& key, size_t textLength);
    char EncryptChar(char textChar, char keyChar);
    char DecryptChar(char textChar, char keyChar);
    bool IsAlpha(char c);
    char ToUpper(char c);
    char ToLower(char c);
};