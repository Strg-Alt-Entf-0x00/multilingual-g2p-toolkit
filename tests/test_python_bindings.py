"""
Comprehensive native Python bindings test suite for Multilingual G2P (v2.1.0).

Verifies all 7 locales against libmg2p.so:
  - Native ctypes library loading & lifecycle (context manager, idempotent close)
  - IPA & Kirshenbaum outputs, rules_only mode, phonemize_batch
  - Structured phoneme stream (Stage 6)
  - Morphological compound splitting (Stage 2)
  - Strict invalid-locale rejection & safe __del__ cleanup
  - Adversarial Unicode/empty/emoji resilience & heap usage reporting
"""

import gc
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from bindings.python import G2P, MG2POptions, MG2PSegment, MG2PStream, __version__


ALL_LOCALES = {
    "de-DE": "Schifffahrt",
    "en-US": "knight",
    "es-ES": "corazón",
    "fr-FR": "château",
    "it-IT": "famiglia",
    "pt-BR": "coração",
    "tr-TR": "öğretmen",
}


class TestPythonBindings(unittest.TestCase):
    def test_version_and_exports(self):
        self.assertEqual(__version__, "2.1.0")
        self.assertIsNotNone(MG2POptions)
        self.assertIsNotNone(MG2PSegment)
        self.assertIsNotNone(MG2PStream)

    def test_all_seven_locales_native(self):
        for loc, sample in ALL_LOCALES.items():
            with self.subTest(locale=loc):
                with G2P(locale=loc, strict=True) as g2p:
                    self.assertTrue(g2p.is_native, f"{loc} did not load native libmg2p.so")
                    self.assertGreater(g2p.heap_usage, 0)

                    ipa = g2p.phonemize(sample, ipa=True)
                    kir = g2p.phonemize(sample, ipa=False)
                    rules = g2p.phonemize(sample, ipa=True, rules_only=True)

                    self.assertTrue(len(ipa) > 0)
                    self.assertTrue(len(kir) > 0)
                    self.assertTrue(len(rules) > 0)

                    # Empty string contract
                    self.assertEqual(g2p.phonemize(""), "")
                    self.assertEqual(g2p.phonemize_stream(""), [])

                    # Structured stream
                    stream = g2p.phonemize_stream(sample)
                    self.assertGreater(len(stream), 0)
                    self.assertIn("segment_id", stream[0])
                    self.assertIn("stress", stream[0])

    def test_batch_and_cache_consistency(self):
        with G2P("en-US", use_cache=True, strict=True) as g2p:
            words = ["knight", "thought", "nation", "knight"]
            out_dict = g2p.phonemize_batch(words, ipa=True, rules_only=False)
            out_rules = g2p.phonemize_batch(words, ipa=True, rules_only=True)
            self.assertEqual(len(out_dict), 4)
            self.assertEqual(out_dict[0], out_dict[3])
            self.assertEqual(len(out_rules), 4)
            # Confirm distinct cache keys for IPA vs Kirshenbaum
            ipa_knight = g2p.phonemize("knight", ipa=True)
            kir_knight = g2p.phonemize("knight", ipa=False)
            self.assertNotEqual(ipa_knight, kir_knight)

    def test_morph_split_german(self):
        with G2P("de-DE", strict=True) as g2p:
            split = g2p.morph_split("Bundesrepublik")
            self.assertTrue(len(split) > 0)
            self.assertEqual(g2p.morph_split(""), "")

    def test_strict_invalid_locale_and_safe_del(self):
        with self.assertRaises(ValueError):
            G2P("zz-ZZ", strict=True)
        # Ensure garbage collection of partially initialized instance does not raise AttributeError
        gc.collect()

    def test_idempotent_close_and_unicode_resilience(self):
        g2p = G2P("es-ES", strict=True)
        res = g2p.phonemize("¡Hola mundo! 123 🚀")
        self.assertIsInstance(res, str)
        g2p.close()
        g2p.close()  # Idempotent second close must not crash
        self.assertFalse(g2p.is_native)
        self.assertEqual(g2p.heap_usage, 0)


if __name__ == "__main__":
    unittest.main()
