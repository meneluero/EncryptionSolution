#include "EncryptorFactory.h"
#include "CaesarEncryptor.h"
#include "VigenereEncryptor.h"
#include <stdexcept>

using namespace std;

unique_ptr<Encryptor> EncryptorFactory::Create(EncryptionAlgorithm algo) {
    switch (algo) {
    case EncryptionAlgorithm::Caesar:
        return make_unique<CaesarEncryptor>();
    case EncryptionAlgorithm::Vigenere:
        return make_unique<VigenereEncryptor>();
    default:
        throw invalid_argument("unsupported algorithm");
    }
}