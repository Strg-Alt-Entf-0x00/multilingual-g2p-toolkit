#include "mg2p.hpp"
#include <iostream>
#include <string>

int main() {
    auto locales = mg2p::Engine::available_locales();
    if (locales.size() != 7) {
        std::cerr << "Expected 7 locales from C++ wrapper, got " << locales.size() << "\n";
        return 1;
    }

    mg2p::Engine de("de-DE");
    mg2p::Engine en("en-US");
    mg2p::Engine es("es-ES");

    std::string de_ipa = de.phonemize("Hallo");
    std::string en_ipa = en.phonemize("hello world");
    std::string es_ipa = es.phonemize("corazón", true);

    if (de_ipa.empty() || en_ipa.find("həlˈoʊ") == std::string::npos || es_ipa.find("θ") == std::string::npos) {
        std::cerr << "Unexpected C++ wrapper outputs: de='" << de_ipa
                  << "' en='" << en_ipa << "' es='" << es_ipa << "'\n";
        return 1;
    }

    auto stream = es.phonemize_stream("español");
    if (stream.empty()) {
        std::cerr << "Empty segment stream from C++ wrapper\n";
        return 1;
    }

    return 0;
}
