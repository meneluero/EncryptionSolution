#include "CaesarEncryptor.h"
#include <stdexcept>
#include <cctype>
using namespace std;

string CaesarEncryptor::Encrypt(const string& input, const string& key) {
    if (key.empty()) throw invalid_argument("key is empty");

    int shift;
    try {
        shift = stoi(key);
    }
    catch (const invalid_argument&) {
        throw invalid_argument("key is not a valid number");
    }
    catch (const out_of_range&) {
        throw invalid_argument("key number is out of range");
    }

    if (shift < 1 || shift > 25) {
        throw invalid_argument("key must be between 1 and 25");
    }

    string result;
    for (char c : input) {
        if (isalpha(c)) {
            char base = isupper(c) ? 'A' : 'a';
            result += static_cast<char>(((c - base + shift) % 26) + base);
        }
        else {
            result += c;
        }
    }
    return result;
}

string CaesarEncryptor::Decrypt(const string& input, const string& key) {
    if (key.empty()) throw invalid_argument("key is empty");

    int shift;
    try {
        shift = stoi(key);
    }
    catch (const invalid_argument&) {
        throw invalid_argument("key is not a valid number");
    }
    catch (const out_of_range&) {
        throw invalid_argument("key number is out of range");
    }

    if (shift < 1 || shift > 25) {
        throw invalid_argument("key must be between 1 and 25");
    }

    string result;
    for (char c : input) {
        if (isalpha(c)) {
            char base = isupper(c) ? 'A' : 'a';
            result += static_cast<char>(((c - base + (26 - shift)) % 26) + base);
        }
        else {
            result += c;
        }
    }
    return result;
}