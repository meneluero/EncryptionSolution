#pragma once
#include "Encryptor.h"
#include <memory>

enum class EncryptionAlgorithm {
    Caesar,
    Vigenere
};

class CaesarEncryptor;
class VigenereEncryptor;

class EncryptorFactory {
public:
    static std::unique_ptr<Encryptor> Create(EncryptionAlgorithm algo);
};