/*
 * HM-10 Initialization for Arduino Mega (Serial3)
 * Logic: Auto-Baud Detect -> Force Disconnect -> Restore Default -> Set Name -> Notify Off -> Reset
 */

// --- USER CONFIGURATION ---
#define CUSTOM_NAME "HM10_Mega" // Max length is 12 characters [1]
// ---------------------------

long baudRates[] = {9600, 19200, 38400, 57600, 115200, 4800, 2400, 1200, 230400};
bool moduleReady = false;

void setup() {
  Serial.begin(115200); // Debug Monitor (USB)
  while (!Serial);
  Serial.println("Initializing HM-10...");

  // 1. Automatic Baud Rate Detection
  for (int i = 0; i < 9; i++) {
    Serial.print("Testing baud rate: ");
    Serial.println(baudRates[i]);
    
    Serial3.begin(baudRates[i]);
    Serial3.setTimeout(100);
    delay(100);

    // 2. Force Disconnection
    // Sending "AT" while connected forces the module to disconnect [2].
    Serial3.print("AT"); 
    
    if (waitForResponse("OK", 800)) {
      Serial.println("HM-10 detected and ready.");
      moduleReady = true;
      break; 
    } else {
      Serial3.end();
      delay(100);
    }
  }

  if (!moduleReady) {
    Serial.println("Failed to detect HM-10. Check VCC and wiring.");
    return;
  }

  // 3. Restore Factory Defaults
  Serial.println("Restoring factory defaults...");
  sendATCommand("AT+RENEW"); // Restores all setup values
  delay(500);

  // 4. Set Custom Name via Macro
  Serial.print("Setting name to: ");
  Serial.println(CUSTOM_NAME);
  String nameCmd = "AT+NAME" + String(CUSTOM_NAME);
  sendATCommand(nameCmd.c_str()); // Max length is 12
  
  // 5. Enable Connection Notifications
  Serial.println("Disabling connection notifications...");
  sendATCommand("AT+NOTI0"); // Do not print OK+CONN / OK+LOST to the Arduino

  // 6. Get the Bluetooth MAC Address
  Serial.println("Querying Bluetooth Address");
  sendATCommand("AT+ADDR?");

  // 7. Restart the module to apply changes
  Serial.println("Restarting module...");
  sendATCommand("AT+RESET"); // Restart the module
  delay(1000);
  Serial3.begin(9600); // Now the module would use baudrate 9600
  
  Serial.println("Initialization Complete.");
}

// Chat: whatever you type in the Serial Monitor (line ending: Newline) is sent
// over Bluetooth, and whatever arrives over Bluetooth is printed here.
const unsigned long RX_GAP_MS = 50; // a pause this long ends an incoming message
String rxBuffer = "";
String txBuffer = "";
unsigned long lastRxTime = 0;

void loop() {
  // 1. Bluetooth -> Serial Monitor: collect a message, print it after a short pause or a newline
  while (Serial3.available()) {
    char c = Serial3.read();
    lastRxTime = millis();
    if (c == '\r' || c == '\n') {
      printReceived();
    } else {
      rxBuffer += c;
    }
  }
  if (rxBuffer.length() > 0 && millis() - lastRxTime > RX_GAP_MS) {
    printReceived();
  }

  // 2. Serial Monitor -> Bluetooth: send each typed line, ending with '\n'
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r' || c == '\n') {
      if (txBuffer.length() > 0) {
        Serial3.print(txBuffer);
        Serial3.print('\n'); // end of message, so the PC can use read_until('\n')
        Serial.print("You: ");
        Serial.println(txBuffer);
        txBuffer = "";
      }
    } else {
      txBuffer += c;
    }
  }
}

void printReceived() {
  if (rxBuffer.length() == 0) return;
  Serial.print("[PC]: ");
  Serial.println(rxBuffer);
  rxBuffer = "";
}

/**
 * Helper to send AT commands (Uppercase, no \r or \n) [6]
 */
void sendATCommand(const char* command) {
  Serial3.print(command);
  waitForResponse("", 1000); 
}

/**
 * Helper to check response for specific substrings
 */
bool waitForResponse(const char* expected, unsigned long timeout) {
  unsigned long start = millis();
  Serial3.setTimeout(timeout);
  String response = Serial3.readString();
  if (response.length() > 0) {
    Serial.print("HM10 Response: ");
    Serial.println(response);
  }
  return (response.indexOf(expected) != -1);
}