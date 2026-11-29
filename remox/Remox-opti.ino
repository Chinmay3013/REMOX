  #include <SPI.h>
  #include <nRF24L01.h>
  #include <RF24.h>
  #include <avr/pgmspace.h>
  #include <SSD1306Ascii.h>
  #include <SSD1306AsciiAvrI2c.h>
  #include <Wire.h>
  #include "pitches.h"
  #include "morse_data.h"

  // ===== CONSTANTS =====
  #define DEVICE_ID 'B'       // Unique device ID
  #define PREFIX_CHAR '^'
  #define SUFFIX_CHAR '~'
  #define XOR_KEY 0x3A

  // ===== PIN DEFINITIONS =====
  #define MODE_BUTTON 2  // Button to switch between TX/RX modes
  #define LED1 4    // PWM
  #define LED2 5    // PWM
  #define LED3 6    // PWM
  #define BUZZER 7  // Piezo buzzer
  #define BTN_RIGHT 3   
  #define BTN_DOWN  A2  
  #define BTN_CENTER A1 
  #define BTN_UP    A0  
  #define BTN_LEFT  A3  

  // ===== TIMING CONSTANTS =====
  #define DOT_DURATION 200
  #define DASH_DURATION 600
  #define LETTER_SPACE 600
  #define WORD_SPACE 1400
  #define MSG_TIMEOUT 5000  // 5 seconds timeout

  // ===== DISPLAY OBJECTS =====
  SSD1306AsciiAvrI2c oled;

  // ===== RADIO OBJECTS =====
  RF24 radio(9, 10);
  const byte ADDRESS[6] = "NODE1";

  // ===== GLOBAL STATE VARIABLES =====
  bool isTx = false;           // TX mode when true, RX mode when false
  bool ledBlinking = false;    // LED state for message visualization
  bool sendingInProgress = false;  // Flag for TX in progress
  bool messageInProgress = false;  // Flag for message reception
  bool waitingForRxComplete = false; // Flag to track RX completion before showing "Done"
  bool rxCompleted = false;    // Flag to indicate receive is complete

  // ===== BUTTON STATE TRACKING =====
  bool lastModeBtn = HIGH;
  bool lastUp = HIGH;
  bool lastDown = HIGH;
  bool lastRight = HIGH;
  bool lastLeft = HIGH;
  bool lastCenter = HIGH;
  bool firstRead = true;       // Flag to ignore first button read after mode change

  // ===== MESSAGE BUFFERS =====
  char morseBuffer[128];       // Buffer for morse symbols (reduced from 256)
  byte morseIndex = 0;
  char decodedBuffer[32];      // Buffer for decoded text (reduced from 64)
  byte decodedIndex = 0;
  String morseToSend = "";
  char currentMessage[33];     // 32 chars max + null terminator
  byte msgLength = 0;
  byte currentCharIndex = 0;
  String rxSymbolQueue = "";   // Queue for visualizing received symbols

  // ===== TIMING VARIABLES =====
  unsigned long nextSendTime = 0;
  unsigned long ledEndTime = 0;
  unsigned long lastMessageTime = 0;
  unsigned long rxCompletionCheckTime = 0;

  // ===== INTRO SEQUENCE DATA =====
  const char* remoxText = "REMOX";
  const int charWidth = 12;
  const int ledPins[5] = {LED1, LED2, LED3, LED2, LED1};
  const int melody[] PROGMEM = { NOTE_B6, NOTE_C7, NOTE_E7, NOTE_F7, NOTE_G7 };
  const int noteDuration = 6;  // 1/8 note duration

  // ===== CHARACTER SET =====
  const char inputCharset[] PROGMEM = "abcdefghijklmnopqrstuvwxyz0123456789";
  const uint8_t charsetLength = 36;  // 26 letters + 10 digits

  // ===== FUNCTION PROTOTYPES =====
  void resetBuffers();
  void introSequence();
  void checkModeButton();
  void handleTransmitterButtons();
  void handleRx();
  void handleTx(const char* message = nullptr);
  void sendMessageFromBuffer();
  void decodeMorse(char* morse);
  void showReceiverUI();
  void renderTransmitterUI();
  void sendEncrypted(char c);
  void DisplayText(const __FlashStringHelper* message, uint8_t y, const uint8_t* font, uint8_t charWidth, const char* align);
  void DisplayTextRam(const char* message, uint8_t y, const uint8_t* font, uint8_t charWidth, const char* align);
  void clearLine(uint8_t y);
  bool decodeMorseSymbol(const char* token, char* result);
  void fadeLed(int pin, int fadeTime);
  void checkRxCompletion();

  void setup() {
    Serial.begin(9600);
    
    // Initialize pins
    pinMode(MODE_BUTTON, INPUT_PULLUP);
    pinMode(LED1, OUTPUT);
    pinMode(LED2, OUTPUT);
    pinMode(LED3, OUTPUT);
    pinMode(BUZZER, OUTPUT);
    pinMode(BTN_RIGHT, INPUT_PULLUP);
    pinMode(BTN_DOWN, INPUT_PULLUP);
    pinMode(BTN_CENTER, INPUT_PULLUP);
    pinMode(BTN_UP, INPUT_PULLUP);
    pinMode(BTN_LEFT, INPUT_PULLUP);
    
    // Initialize display
    Wire.begin();
    oled.begin(&Adafruit128x64, 0x3C);
    oled.setFont(System5x7);
    oled.clear();
    
    // Turn off LEDs and buzzer
    analogWrite(LED1, 0);
    analogWrite(LED2, 0);
    analogWrite(LED3, 0);
    noTone(BUZZER);
    
    // Reset message buffers
    resetBuffers();
    
    // Show intro animation
    introSequence();
    
    // Initialize radio
    radio.begin();
    radio.openReadingPipe(1, ADDRESS);
    radio.openWritingPipe(ADDRESS);
    
  radio.setPALevel(RF24_PA_LOW);
    radio.startListening();
    
    Serial.println(F("REMOX Morse TX/RX Ready"));
  }

  void loop() {
    // Check mode button (TX/RX toggle)
    checkModeButton();
    
    // Check for message timeout
    if (messageInProgress && (millis() - lastMessageTime > MSG_TIMEOUT)) {
      Serial.println(F("Message timeout - resetting buffers"));
      resetBuffers();
      messageInProgress = false;
      
      // If TX was waiting for RX to complete, update status
      if (waitingForRxComplete) {
        waitingForRxComplete = false;
        rxCompleted = true;
      }
    }
    
    // Handle transmission if in progress
    if (isTx && sendingInProgress && millis() >= nextSendTime) {
      if (morseIndex < morseToSend.length()) {
        char symbol = morseToSend.charAt(morseIndex++);
        char encrypted = symbol ^ XOR_KEY;
        radio.write(&encrypted, 1);
        
        // Set timing for next symbol
        switch (symbol) {
          case '.': nextSendTime = millis() + DOT_DURATION * 2; break;
          case '-': nextSendTime = millis() + DASH_DURATION * 2; break;
          case '/': nextSendTime = millis() + WORD_SPACE; break;
          case ' ': nextSendTime = millis() + LETTER_SPACE; break;
          default:  nextSendTime = millis() + 200; break;
        }
      } else {
        // End of message
        sendEncrypted(SUFFIX_CHAR);
        sendingInProgress = false;
        digitalWrite(LED3, LOW);  // TX activity OFF
        Serial.println(F("✅ TX complete"));
        Serial.print(F("💾 Free RAM: "));
        Serial.print(freeRam());
        Serial.println(F(" bytes"));
        
        // Start waiting for RX to complete
        if (!waitingForRxComplete) {
          waitingForRxComplete = true;
          oled.clear();
          DisplayText(F("Receiver decoding..."), 30, System5x7, 6, "c");
          rxCompletionCheckTime = millis() + 500; // Check for RX completion every 500ms
        }
      }
    }

    // Check if we need to update RX completion status
    if (waitingForRxComplete && millis() >= rxCompletionCheckTime) {
      checkRxCompletion();
      rxCompletionCheckTime = millis() + 500; // Check again in 500ms
    }
    
    // If RX is complete, show Done message and reset
    if (rxCompleted) {
      oled.clear();
      DisplayText(F("Done"), 30, System5x7, 6, "c");
      delay(1000);
      
      // Reset flags and show transmitter UI
      rxCompleted = false;
      waitingForRxComplete = false;
      
      // Reset message buffer after sending
      msgLength = 0;
      currentMessage[0] = '\0';
      renderTransmitterUI();
    }

    // Handle transmitter or receiver mode
    if (isTx) {
      handleTransmitterButtons();
    } else {
      handleRx();
    }
    
    // Process queued symbols for visualization
    if (!isTx && rxSymbolQueue.length() > 0 && !ledBlinking && millis() >= ledEndTime) {
      char symbol = rxSymbolQueue.charAt(0);
      rxSymbolQueue.remove(0, 1);

      switch (symbol) {
        case '.':
          analogWrite(LED2, 128);
          tone(BUZZER, 800);
          ledEndTime = millis() + DOT_DURATION;
          break;
        case '-':
          analogWrite(LED2, 255);
          tone(BUZZER, 800);
          ledEndTime = millis() + DASH_DURATION;
          break;
        case '/':
          analogWrite(LED2, 0);
          noTone(BUZZER);
          ledEndTime = millis() + WORD_SPACE;
          break;
        case ' ':
          analogWrite(LED2, 0);
          noTone(BUZZER);
          ledEndTime = millis() + LETTER_SPACE;
          break;
      }

      ledBlinking = true;
    }

    // Turn off LED and buzzer once timing completes
    if (ledBlinking && millis() >= ledEndTime) {
      analogWrite(LED2, 0);
      noTone(BUZZER);
      ledBlinking = false;
    }
  }

  // Check if receiver has completed its task
  void checkRxCompletion() {
    if (!messageInProgress && !ledBlinking && rxSymbolQueue.length() == 0) {
      rxCompleted = true;
    }
  }

  // Reset all message buffers
  void resetBuffers() {
    memset(morseBuffer, 0, sizeof(morseBuffer));
    memset(decodedBuffer, 0, sizeof(decodedBuffer));
    morseIndex = 0;
    decodedIndex = 0;
    rxSymbolQueue = "";
  }

  // Check and handle mode switch button
  void checkModeButton() {
    bool current = digitalRead(MODE_BUTTON);
    if (lastModeBtn == HIGH && current == LOW) {
      isTx = !isTx;
      Serial.println(isTx ? F("TX MODE") : F("RX MODE"));
      
      if (isTx) {
        radio.stopListening();
        firstRead = true;  // Reset button state history
        renderTransmitterUI();  // Draw TX UI
      } else {
        radio.startListening();
        resetBuffers();
        showReceiverUI();  // Draw RX UI
      }
      
      // Reset all transmission-related flags
      waitingForRxComplete = false;
      rxCompleted = false;
      
      delay(300);  // Debounce
    }
    lastModeBtn = current;
  }

  // Display text strings stored in flash memory
  void DisplayText(const __FlashStringHelper* message, uint8_t y, const uint8_t* font, uint8_t charWidth, const char* align) {
    char text[32];
    strncpy_P(text, (PGM_P)message, sizeof(text));
    text[sizeof(text) - 1] = '\0';
    DisplayTextRam(text, y, font, charWidth, align);  // Reuse RAM logic
  }

  // Display text strings stored in RAM
  void DisplayTextRam(const char* message, uint8_t y, const uint8_t* font, uint8_t charWidth, const char* align) {
    oled.setFont(font);
    uint8_t len = strlen(message);

    if (len <= 21) {
      // Single line display
      uint8_t x = 0;
      if (align[0] == 'c') x = (128 - len * charWidth) / 2;
      else if (align[0] == 'r') x = 128 - len * charWidth;
      oled.setCursor(x, y);
      oled.println(message);
    } else {
      // Multi-line display with 21 chars per line
      oled.setCursor(0, y);
      for (uint8_t i = 0; i < 21; i++) {
        oled.print(message[i]);
      }
      oled.println();

      oled.setCursor(0, y + 8);  // Next line
      oled.print(F("     "));     // Indent under "MSG: "
      
      for (uint8_t i = 21; i < len; i++) {
        oled.print(message[i]);
      }
      oled.println();
    }
  }

  // Clear a line on the OLED display
  void clearLine(uint8_t y) {
    oled.setCursor(0, y);
    for (uint8_t i = 0; i < 21; i++) {
      oled.print(" ");
    }
  }

  // Handle transmission of a message
  void handleTx(const char* overrideMessage) {
    String msg;

    if (overrideMessage != nullptr) {
      msg = String(overrideMessage);
    } else {
      // Read from Serial if no override message
      while (Serial.available()) {
        char c = Serial.read();
        if (c != '\n' && c != '\r') {
          msg += c;
        }
      }
    }

    if (msg.length() == 0) return;

    msg.toUpperCase();
    morseToSend = "";
    morseIndex = 0;

    // Build Morse message with prefix and ID
    morseToSend += PREFIX_CHAR;
    morseToSend += DEVICE_ID;
    morseToSend += ':';

    // Convert each character to morse
    for (uint8_t i = 0; i < msg.length(); i++) {
      char c = msg[i];
      
      if (c >= 'A' && c <= 'Z') {
        // Get morse code for letter from program memory
        addMorseCodeFromPgm(&morseTable[c - 'A']);
      } 
      else if (c >= '0' && c <= '9') {
        // Get morse code for digit from program memory
        addMorseCodeFromPgm(&digitTable[c - '0']);
      } 
      else if (c == ' ') {
        morseToSend += "/ ";  // Word space
      }
    }

    morseToSend += SUFFIX_CHAR;

    // Start non-blocking transmission
    nextSendTime = millis();
    sendingInProgress = true;
    digitalWrite(LED3, HIGH);  // TX LED ON

    Serial.print(F("🔊 Morse TX Queued: "));
    Serial.println(morseToSend);
  }

  // Helper function to get morse code from program memory
  void addMorseCodeFromPgm(const char* const* codePtr) {
    const char* code = (const char*)pgm_read_word(codePtr);
    char tempCode[10];
    strncpy_P(tempCode, code, sizeof(tempCode)-1);
    tempCode[sizeof(tempCode)-1] = '\0';
    
    morseToSend += tempCode;
    morseToSend += ' ';
  }

  // Send encrypted character
  void sendEncrypted(char c) {
    char encrypted = c ^ XOR_KEY;
    radio.write(&encrypted, 1);
    delay(10);
  }

  // Handle radio reception
  void handleRx() {
    static bool capturingID = false;
    static char fromID[8] = {0}; // Reduced buffer size from 16
    
    if (!radio.available()) return;

    char incoming;
    radio.read(&incoming, 1);
    incoming ^= XOR_KEY;
    
    // Update last message activity timestamp
    lastMessageTime = millis();
    messageInProgress = true;
    
    // Start of new message
    if (incoming == PREFIX_CHAR) {
      Serial.println(F("New message starting"));
      morseIndex = 0;
      decodedIndex = 0;
      memset(fromID, 0, sizeof(fromID));
      memset(morseBuffer, 0, sizeof(morseBuffer));
      memset(decodedBuffer, 0, sizeof(decodedBuffer));
      capturingID = true;
      return;
    }

    // Handle sender ID capture
    if (capturingID) {
      if (incoming == ':') {
        fromID[decodedIndex] = '\0';  // End ID
        
        // Display sender info on OLED
        char fromLine[16];
        if (decodedIndex > 0) {
          snprintf(fromLine, sizeof(fromLine), "FROM: %s", fromID);
        } else {
          snprintf(fromLine, sizeof(fromLine), "FROM: Unknown");
        }
        
        Serial.println(fromLine);
        oled.clear();
        DisplayText(F("REMOX"), 0, Verdana12_bold, 7, "l");
        DisplayText(F("Mode : Receiver"), 18, Callibri11_italic, 6, "l");
        DisplayTextRam(fromLine, 36, System5x7, 6, "left");
        
        capturingID = false;
        decodedIndex = 0; // Reset for message
      } 
      else if (decodedIndex < sizeof(fromID) - 1) {
        fromID[decodedIndex++] = incoming;
      }
      return;
    }

    // End of message
    if (incoming == SUFFIX_CHAR) {
      if (morseIndex > 0) {  // Only decode if something is there
        morseBuffer[morseIndex] = '\0';
        Serial.print(F("MORSE: "));
        Serial.println(morseBuffer);
        
        // Check if message has valid content before decoding
        if (strstr(morseBuffer, ".") || strstr(morseBuffer, "-")) {
          decodeMorse(morseBuffer);
        } else {
          Serial.println(F("Empty or invalid morse message"));
        }
      }
      digitalWrite(LED1, LOW);
      morseIndex = 0;  // Always reset for next message
      messageInProgress = false;
      return;
    }

    // Process incoming morse symbols
    digitalWrite(LED1, HIGH);  // RX active
    if (incoming == '.' || incoming == '-' || incoming == '/' || incoming == ' ') {
      rxSymbolQueue += incoming;

      // Append to morseBuffer[] as well
      if (morseIndex < sizeof(morseBuffer) - 1) {
        morseBuffer[morseIndex++] = incoming;
        morseBuffer[morseIndex] = '\0';
      }
    }
  }

  // Try to decode a single morse symbol to a character
  bool decodeMorseSymbol(const char* token, char* result) {
    // Check letters A-Z
    for (int i = 0; i < 26; i++) {
      const char* code = (const char*)pgm_read_word(&morseTable[i]);
      char tempCode[10];
      strncpy_P(tempCode, code, sizeof(tempCode)-1);
      tempCode[sizeof(tempCode)-1] = '\0';
      
      if (strcmp(token, tempCode) == 0) {
        *result = 'A' + i;
        return true;
      }
    }
    
    // Check digits 0-9
    for (int i = 0; i < 10; i++) {
      const char* code = (const char*)pgm_read_word(&digitTable[i]);
      char tempCode[10];
      strncpy_P(tempCode, code, sizeof(tempCode)-1);
      tempCode[sizeof(tempCode)-1] = '\0';
      
      if (strcmp(token, tempCode) == 0) {
        *result = '0' + i;
        return true;
      }
    }
    
    return false;
  }

  // Decode full morse message to text
  void decodeMorse(char* morse) {
    // Clear decoded buffer before starting
    memset(decodedBuffer, 0, sizeof(decodedBuffer));
    decodedIndex = 0;
    
    char* token = strtok(morse, " ");
    while (token && decodedIndex < sizeof(decodedBuffer) - 1) {
      if (strcmp(token, "/") == 0) {
        decodedBuffer[decodedIndex++] = ' ';  // decode word space
      } else {
        char decodedChar;
        if (decodeMorseSymbol(token, &decodedChar)) {
          decodedBuffer[decodedIndex++] = decodedChar;
        } else if (strlen(token) > 0) {
          decodedBuffer[decodedIndex++] = '?'; // Unrecognized pattern
        }
      }
      token = strtok(NULL, " ");
    }
    
    decodedBuffer[decodedIndex] = '\0';
    
    // Display decoded message
    char msgLine[32];
    snprintf(msgLine, sizeof(msgLine), "MSG: %s", decodedBuffer);
    Serial.println(msgLine);
    Serial.print(F("💾 Free RAM: "));
    Serial.print(freeRam());
    Serial.println(F(" bytes"));
    
    // Clear the display line before showing new message
    clearLine(50);
    
    // Display fresh message
    DisplayTextRam(msgLine, 50, System5x7, 6, "left");
  }

  // Show the transmitter UI
  void renderTransmitterUI() {
    oled.clear();
    DisplayText(F("REMOX"), 0, Verdana12_bold, 7, "l");
    DisplayText(F("Mode : Transmitter"), 18, Callibri11_italic, 6, "l");

    // Show message input preview
    if (msgLength > 21) {
      char line1[22], line2[22];
      memcpy(line1, currentMessage, 21);
      line1[21] = '\0';
      memcpy(line2, currentMessage + 21, msgLength - 21);
      line2[msgLength - 21] = '\0';

      DisplayTextRam(line1, 30, System5x7, 6, "left");
      DisplayTextRam(line2, 38, System5x7, 6, "left");
    } else {
      DisplayTextRam(currentMessage, 30, System5x7, 6, "left");
    }

    // Show current letter at the bottom and character count
    char currentChar[22] = "Current Letter: ";
    currentChar[15] = pgm_read_byte(&inputCharset[currentCharIndex]);
    currentChar[16] = '\0';
    DisplayTextRam(currentChar, 48, System5x7, 6, "left");
    
    // Show character count
    char charCount[22];
    snprintf(charCount, sizeof(charCount), "Chars Used: %d/32", msgLength);
    DisplayTextRam(charCount, 56, System5x7, 6, "left");
  }

  // Handle button presses in transmitter mode
  void handleTransmitterButtons() {
    if (firstRead) {
      lastUp = digitalRead(BTN_UP);
      lastDown = digitalRead(BTN_DOWN);
      lastRight = digitalRead(BTN_RIGHT);
      lastLeft = digitalRead(BTN_LEFT);
      lastCenter = digitalRead(BTN_CENTER);
      firstRead = false;
      return;  // skip the first read cycle after mode switch
    }
    
    bool currentUp = digitalRead(BTN_UP);
    bool currentDown = digitalRead(BTN_DOWN);
    bool currentRight = digitalRead(BTN_RIGHT);
    bool currentLeft = digitalRead(BTN_LEFT);
    bool currentCenter = digitalRead(BTN_CENTER);

    // Check each button for press events
    if (lastUp == HIGH && currentUp == LOW) {
      currentCharIndex = (currentCharIndex + 1) % charsetLength;
      renderTransmitterUI();
    }
    
    if (lastDown == HIGH && currentDown == LOW) {
      currentCharIndex = (currentCharIndex == 0) ? charsetLength - 1 : currentCharIndex - 1;
      renderTransmitterUI();
    }
    
    if (lastRight == HIGH && currentRight == LOW && msgLength < 32) {
      currentMessage[msgLength++] = pgm_read_byte(&inputCharset[currentCharIndex]);
      currentMessage[msgLength] = '\0';
      renderTransmitterUI();
    }
    
    if (lastLeft == HIGH && currentLeft == LOW && msgLength > 0) {
      msgLength--;
      currentMessage[msgLength] = '\0';
      renderTransmitterUI();
    }
    
    if (lastCenter == HIGH && currentCenter == LOW && msgLength > 0) {
      sendMessageFromBuffer();
    }

    // Update button states for next loop
    lastUp = currentUp;
    lastDown = currentDown;
    lastRight = currentRight;
    lastLeft = currentLeft;
    lastCenter = currentCenter;
  }

  // Send message from the current input buffer
  void sendMessageFromBuffer() {
    oled.clear();
    DisplayText(F("Sending..."), 30, System5x7, 6, "c");

    handleTx(currentMessage);  // Call the actual handler
  }

  // Show the receiver UI
  void showReceiverUI() {
    oled.clear();
    DisplayText(F("REMOX"), 0, Verdana12_bold, 7, "l");
    DisplayText(F("Mode : Receiver"), 18, Callibri11_italic, 6, "l");
    DisplayText(F("Ready to receive"), 36, System5x7, 6, "l");
  }

  // Fade LED for intro sequence
  void fadeLed(int pin, int fadeTime = 120) {
    for (int b = 0; b <= 255; b += 15) {
      analogWrite(pin, b);
      delay(fadeTime / 34);
    }
    for (int b = 255; b >= 0; b -= 15) {
      analogWrite(pin, b);
      delay(fadeTime / 34);
    }
  }

  // Initialize with intro animation and sound
  void introSequence() {
    oled.clear();
    oled.setFont(System5x7);
    oled.set2X();

    int textWidth = strlen(remoxText) * charWidth;
    int startX = (128 - textWidth) / 2;

    for (int i = 0; i < 5; i++) {
      oled.setCursor(startX + i * charWidth, 3);
      oled.print(remoxText[i]);

      int duration = 1000 / noteDuration;  // All notes use 1/8
      tone(BUZZER, pgm_read_word(&melody[i]), duration);
      fadeLed(ledPins[i], duration);
      noTone(BUZZER);
    }
    
    oled.clear();
    oled.set1X();
    oled.setCursor(0, 0);
    oled.print(remoxText);
    showReceiverUI();
  }

  int freeRam() {
    extern int __heap_start, *__brkval;
    int v;
    return (int)&v - (__brkval == 0 ? (int)&__heap_start : (int)__brkval);
  }