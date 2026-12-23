export interface LinguisticPreset {
  label: string;
  text: string;
  note: string;
}

export const LOCALE_PRESETS: Record<string, LinguisticPreset[]> = {
  'de-DE': [
    {
      label: 'Compounds & Final Devoicing',
      text: 'Guten Tag! Die Kinderstube am Bahnhof hat 42 Fenster.',
      note: 'Morphological splitting, final obstruent devoicing, and German number expansion',
    },
    {
      label: 'Ich/Ach-Laut & -ig Spirantization',
      text: 'Der König liest richtig wichtige Bücher in der Nacht.',
      note: 'Palatal vs. velar fricative allophony and coda -ig spirantization',
    },
  ],
  'en-US': [
    {
      label: 'Open Vocabulary & Suffixes',
      text: 'Dr. Smith walked 42 miles to gather scientific information.',
      note: 'Abbreviation & number normalization, -ed allomorphy, and -tion stress assignment',
    },
    {
      label: 'Irregulars vs. Magic-E',
      text: 'Through the quiet night, the knight knew how to make light.',
      note: 'Minimal irregular sight-word lexicon paired with silent-kn, -igh, and magic-e rules',
    },
  ],
  'es-ES': [
    {
      label: 'Castilian Ceceo & Spirantization',
      text: '¡Hola mundo! El corazón español late rápidamente en Madrid.',
      note: 'RAE orthography, [θ], intervocalic [β, ð, ɣ], and -mente stress rules',
    },
    {
      label: 'Trills, Nasals & Accents',
      text: 'El perro corre por el jardín con un pingüino fácil y feliz.',
      note: 'Tap/trill contrast, velar nasal assimilation, diaeresis, and written tilde stress',
    },
  ],
  'fr-FR': [
    {
      label: 'Nasal Vowels & Silent Finals',
      text: 'Bonjour! Un grand enfant regarde le château blanc sous le soleil.',
      note: 'Oral vs. nasal vowel synthesis, CaReFuL silent finals, and oxytonic stress',
    },
    {
      label: 'Palatals & Liaison Patterns',
      text: 'La musique française résonne dans la montagne pendant la nuit.',
      note: 'Intervocalic voicing, palatal [ɲ], glide [ɥ], and nasal coda constraints',
    },
  ],
  'it-IT': [
    {
      label: 'Gemination & Palatals',
      text: 'Ciao! Un cappuccino caldo, una pizza e gli gnocchi della famiglia.',
      note: 'Distinctive consonant gemination [ː], palatal [ʎ, ɲ, tʃ], and open mid vowels',
    },
    {
      label: 'Proparoxytones & Clusters',
      text: 'La musica italiana risuona al telefono vicino alla stazione.',
      note: 'Antepenultimate stress detection (-ica, -fono) and velar nasal assimilation',
    },
  ],
  'pt-BR': [
    {
      label: 'Nasal Diphthongs & Palatalization',
      text: 'Bom dia! O coração do Brasil bate forte na cidade de noite.',
      note: 'Nasal diphthongs [ɐ̃w̃], coda-L vocalization [w], and [tʃ, dʒ] before [i]',
    },
    {
      label: 'Final Raising & Palatals',
      text: 'Meu filho tem muito trabalho no hotel perto da floresta.',
      note: 'Final vowel raising (-e/-o/-a), palatal [ʎ], and open mid vowels before coda-L',
    },
  ],
  'tr-TR': [
    {
      label: 'Soft-G & Front Harmony',
      text: 'Merhaba! Güzel çiçekler dağlarda ve güneşli bahçelerde açar.',
      note: 'Compensatory vowel lengthening for ğ, palatal [c, ɟ, lʲ], and Turkish case folding',
    },
    {
      label: 'Gemination & Dotless-I',
      text: 'Teşekkür ederim, İstanbul sabah ışığında çok sıcak ve güzel.',
      note: 'Geminate length marking, dotless ı [ɯ], and exception stress in proper names',
    },
  ],
};
