#include "VigenereEncryptor.h"
#include <stdexcept>
#include <cctype>
#include <algorithm>
using namespace std;

string VigenereEncryptor::Encrypt(const string& input, const string& key) {
    if (key.empty()) {
        throw invalid_argument("Key cannot be empty");
    }

    for (char c : key) {
        if (!IsAlpha(c)) {
            throw invalid_argument("Key must contain only letters");
        }
    }

    string result;
    result.reserve(input.size());
    string preparedKey = PrepareKey(key, input.size());
    size_t keyIndex = 0;

    for (char inputChar : input) {
        if (IsAlpha(inputChar)) {
            char keyChar = preparedKey[keyIndex % preparedKey.length()];
            result += EncryptChar(inputChar, keyChar);
            keyIndex++;
        }
        else {
            result += inputChar;
        }
    }
    return result;
}

string VigenereEncryptor::Decrypt(const string& input, const string& key) {
    if (key.empty()) {
        throw invalid_argument("Key cannot be empty");
    }

    for (char c : key) {
        if (!IsAlpha(c)) {
            throw invalid_argument("Key must contain only letters");
        }
    }

    string result;
    result.reserve(input.size());
    string preparedKey = PrepareKey(key, input.size());
    size_t keyIndex = 0;

    for (char inputChar : input) {
        if (IsAlpha(inputChar)) {
            char keyChar = preparedKey[keyIndex % preparedKey.length()];
            result += DecryptChar(inputChar, keyChar);
            keyIndex++;
        }
        else {
            result += inputChar;
        }
    }
    return result;
}

string VigenereEncryptor::PrepareKey(const string& key, size_t textLength) {
    string preparedKey;
    preparedKey.reserve(key.length());

    for (char c : key) {
        if (IsAlpha(c)) {
            preparedKey += ToUpper(c);
        }
    }

    if (preparedKey.empty()) {
        throw invalid_argument("Key must contain at least one letter");
    }

    return preparedKey;
}

char VigenereEncryptor::EncryptChar(char textChar, char keyChar) {
    bool isUpperCase = isupper(textChar);
    char upperText = ToUpper(textChar);
    char upperKey = ToUpper(keyChar);

    int textValue = upperText - 'A';
    int keyValue = upperKey - 'A';
    int encryptedValue = (textValue + keyValue) % 26;

    char encryptedChar = static_cast<char>('A' + encryptedValue);
    return isUpperCase ? encryptedChar : ToLower(encryptedChar);
}

char VigenereEncryptor::DecryptChar(char textChar, char keyChar) {
    bool isUpperCase = isupper(textChar);
    char upperText = ToUpper(textChar);
    char upperKey = ToUpper(keyChar);

    int textValue = upperText - 'A';
    int keyValue = upperKey - 'A';
    int decryptedValue = (textValue - keyValue + 26) % 26;

    char decryptedChar = static_cast<char>('A' + decryptedValue);
    return isUpperCase ? decryptedChar : ToLower(decryptedChar);
}

bool VigenereEncryptor::IsAlpha(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

char VigenereEncryptor::ToUpper(char c) {
    return (c >= 'a' && c <= 'z') ? (c - 'a' + 'A') : c;
}

char VigenereEncryptor::ToLower(char c) {
    return (c >= 'A' && c <= 'Z') ? (c - 'A' + 'a') : c;
}