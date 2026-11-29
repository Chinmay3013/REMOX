  #ifndef MORSE_DATA_H
  #define MORSE_DATA_H

  #include <avr/pgmspace.h>

  // Morse code patterns for letters A-Z
  const char morseA[] PROGMEM = ".-";
  const char morseB[] PROGMEM = "-...";
  const char morseC[] PROGMEM = "-.-.";
  const char morseD[] PROGMEM = "-..";
  const char morseE[] PROGMEM = ".";
  const char morseF[] PROGMEM = "..-.";
  const char morseG[] PROGMEM = "--.";
  const char morseH[] PROGMEM = "....";
  const char morseI[] PROGMEM = "..";
  const char morseJ[] PROGMEM = ".---";
  const char morseK[] PROGMEM = "-.-";
  const char morseL[] PROGMEM = ".-..";
  const char morseM[] PROGMEM = "--";
  const char morseN[] PROGMEM = "-.";
  const char morseO[] PROGMEM = "---";
  const char morseP[] PROGMEM = ".--.";
  const char morseQ[] PROGMEM = "--.-";
  const char morseR[] PROGMEM = ".-.";
  const char morseS[] PROGMEM = "...";
  const char morseT[] PROGMEM = "-";
  const char morseU[] PROGMEM = "..-";
  const char morseV[] PROGMEM = "...-";
  const char morseW[] PROGMEM = ".--";
  const char morseX[] PROGMEM = "-..-";
  const char morseY[] PROGMEM = "-.--";
  const char morseZ[] PROGMEM = "--..";

  // Morse code patterns for digits 0-9
  const char morse0[] PROGMEM = "-----";
  const char morse1[] PROGMEM = ".----";
  const char morse2[] PROGMEM = "..---";
  const char morse3[] PROGMEM = "...--";
  const char morse4[] PROGMEM = "....-";
  const char morse5[] PROGMEM = ".....";
  const char morse6[] PROGMEM = "-....";
  const char morse7[] PROGMEM = "--...";
  const char morse8[] PROGMEM = "---..";
  const char morse9[] PROGMEM = "----.";

  // Tables of pointers to morse code patterns
  const char* const morseTable[] PROGMEM = {
    morseA, morseB, morseC, morseD, morseE, morseF,
    morseG, morseH, morseI, morseJ, morseK, morseL,
    morseM, morseN, morseO, morseP, morseQ, morseR,
    morseS, morseT, morseU, morseV, morseW, morseX,
    morseY, morseZ
  };
  const char* const digitTable[] PROGMEM = {
    morse0, morse1, morse2, morse3, morse4,
    morse5, morse6, morse7, morse8, morse9
  };

  // Function to add morse code from program memory to a string
  void addMorseCodeFromPgm(const char* const* codePtr);

  #endif // MORSE_DATA_H