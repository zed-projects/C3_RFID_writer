/*
  PN532 NTAG reader /writer example for Adafruit ST7735 TFT display

      NTAG2x3 cards have 39*4 bytes of user pages (156 user bytes),
      starting at page 4 ... larger cards just add pages to the end of
      this range:

      See: http://www.nxp.com/documents/short_data_sheet/NTAG203_SDS.pdf

      TAG Type       PAGES   USER START    USER STOP
      --------       -----   ----------    ---------
      NTAG 203       42      4             39
      NTAG 213       45      4             39
      NTAG 215       135     4             129
      NTAG 216       231     4             2254
*/

#include <Arduino.h>         // Main Arduino library
#include <SPI.h>             // SPI library
#include <Adafruit_PN532.h>  // PN532 NFC library
#include <Adafruit_GFX.h>    // Core graphics library
#include <Adafruit_ST7789.h> // Hardware-specific library for ST7735

#define PN532_SCK (2)  // SPI clock pin
#define PN532_MOSI (4) // SPI MOSI pin
#define PN532_SS (6)   // PN532 SS pin
#define PN532_MISO (3) // SPI MISO pin

// ST7789 TFT display configuration for hardware SPI mosi and sck pins default to  d4 and d2 respectively, so we don't need to define
#define TFT_CS (5)  // TFT CS pin
#define TFT_RST (0) // TFT reset pin
#define TFT_DC (1)  // TFT DC pin

// push button switch pins
#define SWITCH1_PIN (10) // switch pin 1 (UP)
#define SWITCH2_PIN (20) // switch pin 2 (DOWN
#define SWITCH3_PIN (21) // switch pin 3 (OK/SELECT)

// Create instances for the PN532 NFC reader and the ST7789 TFT display
Adafruit_PN532 nfc(PN532_SS);                                   // Hardware SPI instance for PN532 NFC reader (using default SPI pins)
Adafruit_ST7789 tft = Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST); // Hardware SPI instance for ST7789 TFT

// Function prototypes
void InitDisplay();                                           // Function prototype for initializing the display with text and PN532 firmware version information
void displayUID(uint8_t *uid, uint8_t uidLength);             // Function prototype for displaying the UID on the TFT display
void PrintHexChar(const byte *data, const uint32_t numBytes); // Function prototype for printing hex values and corresponding ASCII characters on the TFT display
void Mode0();                                                 // Function prototype for Mode 0 (Rfid Reader mode)
void checkMode();                                             // Function prototype for checking the current mode and updating the display accordingly

void ARDUINO_ISR_ATTR checkSwitches(); // Function prototype for checking the state of the switches and updating the mode variable accordingly

// Global variables for switch states (not used in this example)
uint8_t cardType;                      // Variable to track the success of NFC operations
uint8_t uid[] = {0, 0, 0, 0, 0, 0, 0}; // Buffer to store the returned UID
uint8_t uidLength;                     // Length of the UID (4 or 7 bytes depending on ISO14443A card type)
uint8_t data[32];                      // Buffer to store the data read from the NFC tag

volatile uint8_t mode = 0;                 // Initialize mode to 0 (default Rfid Reader mode)
volatile bool btn_pressed = false;         // Variable to track the state of the up/ down switches
volatile bool btn_select = false;          // Variable to track the state of the select switch
volatile uint32_t debounceDelay = 50;      // Debounce delay in milliseconds for switch state changes
volatile uint32_t last_interrupt_time = 0; // Variable to track the last interrupt time for debouncing

// The setup function runs once when you press reset or power the board
void setup(void)
{
  Serial.begin(115200); // Initialize serial communication for debugging

  pinMode(SWITCH1_PIN, INPUT); // Set switch pin 1 as input
  pinMode(SWITCH2_PIN, INPUT); // Set switch pin 2 as input
  pinMode(SWITCH3_PIN, INPUT); // Set switch pin 3 as input

  nfc.begin(); // Initialize the PN532 NFC reader

  // Initialize the ST7789 TFT display
  tft.init(240, 240, TFT_RST); // Init ST7789 chip, 240x240 pixels, using the reset pin defined as TFT_RST
  tft.setSPISpeed(100000000);  // Set SPI speed for the TFT display (50 MHz)
  tft.setRotation(1);          // Set the display rotation (0-3)

  InitDisplay(); // Show initial display text and PN532 firmware version information

  tft.setTextSize(1);             // Set text size to 1 for instructions
  tft.setCursor(10, 232);         // Set cursor position for text
  tft.setTextColor(ST77XX_WHITE); // Set text color to white for instructions
  tft.println("mode: 0 Ready");   // Print the current mode on the display

  // Attach interrupts for the switch pins to call the corresponding checkSwitch functions on state change (active LOW)
  attachInterrupt(digitalPinToInterrupt(SWITCH1_PIN), checkSwitches, FALLING); // Attach an interrupt to switch pin 1 to call checkSwitches function on state change
  attachInterrupt(digitalPinToInterrupt(SWITCH2_PIN), checkSwitches, FALLING); // Attach an interrupt to switch pin 2 to call checkSwitches function on state change
  attachInterrupt(digitalPinToInterrupt(SWITCH3_PIN), checkSwitches, FALLING); // Attach an interrupt to switch pin 3 to call checkSwitches function on state change

  interrupts(); // Enable interrupts for switch state changes
}

void loop(void)
{
  // choose the function to call based on the current mode value (0 for Rfid Reader mode, 1 for future mode, etc.)
  checkMode(); // Check the current mode and update the display accordingly based on switch inputs

  switch (mode)
  {
  case 0:
    Mode0(); // Call the function for Mode 0 (Rfid Reader mode)
    break;
  case 1:
    // Future mode 1 function call goes here
    break;
  case 2:
    // Future mode 2 function call goes here
    break;
  // Add more cases for additional modes as needed
  default:
    break;
  }
} // End of the main loop

// initial display text and PN532 firmware version information
void InitDisplay()
{
  uint32_t versiondata = nfc.getFirmwareVersion();
  if (!versiondata)
  {
    tft.print("Didn't find PN53x board");
    while (1)
      ; // halt
  }

  tft.fillScreen(ST77XX_BLACK);      // Clear the display with black color
  tft.setTextColor(ST77XX_YELLOW);   // Set text color to yellow
  tft.setTextSize(2);                // Set text size to 2
  tft.setCursor(10, 1);              // Set cursor position for text
  tft.println("NTAG Rfid Utilitiy"); // Print title on the display
}

// Display the UID on the TFT display
void displayUID(uint8_t *uid, uint8_t uidLength)
{
  tft.setTextSize(1);                         // Set text size to 1 for UID display
  tft.fillRect(0, 232, 240, 8, ST77XX_BLACK); // Clear the instruction area with black color
  tft.setCursor(10, 232);                     // Set cursor position for text
  tft.setTextColor(ST77XX_YELLOW);            // Set text color to yellow
  tft.print("UID: ");
  for (uint8_t i = 0; i < uidLength; i++)
  {
    if (uid[i] < 0x10)
    {
      tft.print("0"); // Add leading zero for single-digit hex values
    }
    tft.print(uid[i], HEX);
    if (i < uidLength - 1)
    {
      tft.print(":");
    }
  }
}

// Function to print hex values and corresponding ASCII characters on the TFT display, similar to a hex dump format.
void PrintHexChar(const byte *data, const uint32_t numBytes)
{
  uint32_t szPos;
  for (szPos = 0; szPos < numBytes; szPos++)
  {
    // Append leading 0 for small values
    if (data[szPos] <= 0xF)
      tft.print(F("0"));
    tft.print(data[szPos], HEX);
    if ((numBytes > 1) && (szPos != numBytes - 1))
    {
      tft.print(F(" "));
    }
  }
  tft.print(F(" "));
  for (szPos = 0; szPos < numBytes; szPos++)
  {
    if (data[szPos] <= 0x1F)
      tft.print(F("."));
    else
      tft.print((char)data[szPos]);
  }
}

void ARDUINO_ISR_ATTR checkSwitches()
{
  while (true)
  {
    /* code */
  }
  
  noInterrupts(); // Disable interrupts to prevent multiple triggers while checking switch states
  while (millis() - last_interrupt_time < debounceDelay)
    ; // wait for debounce delay to pass before checking switch states (debouncing)

  if (digitalRead(SWITCH1_PIN) == LOW) // Check if switch 1 is pressed (active LOW)
  {
    mode++; // Increment mode if switch 1 is confirmed pressed (active LOW)
  }
  if (digitalRead(SWITCH2_PIN) == LOW) // Check if switch 2 is pressed (active LOW)
  {
    mode--; // Decrement mode if switch 2 is confirmed pressed (active LOW)
  }

  if (digitalRead(SWITCH3_PIN) == LOW) // Check if switch 3 is pressed (active LOW)
  {
    btn_select = true; // Set select to true if switch 3 is confirmed pressed (active LOW)
  }

  if (mode > 2)
  {
    mode = 0; // Wrap around to mode 0 if it exceeds the maximum
  }

  btn_pressed = true; // Set pressed to true if switch 1 is confirmed pressed (active LOW)
  interrupts();       // Re-enable interrupts after checking switch states
}

// Code for Mode 0 (Rfid Reader mode)
void Mode0()
{
  // check for an NTAG203 card.  When one is found 'uid' will be populated with
  // the UID, and uidLength will indicate the size of the UUID (normally 7)

  bool cardDetected = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength);

  if (cardDetected) // A card has been detected
  {

    displayUID(uid, uidLength); // Display the UID on the TFT display

    if (uidLength == 7)
    {

      int linepos = 0;  // Position within the line for hex values and ASCII characters
      int horizpos = 0; // Position within the line for page numbers

      tft.setTextColor(ST77XX_WHITE); // Set text color to white for hex values and ASCII characters
      for (uint8_t i = 0; i < 45; i++)
      {
        uint8_t pageRead = nfc.ntag2xx_ReadPage(i, data);
        tft.fillRect(horizpos, linepos, 120, 10, ST77XX_BLACK); // Clear the area where we want to print next
        tft.setCursor(horizpos, linepos);                       // Set cursor position for text
        // Display the current page number
        if (i < 10)
        {
          tft.print("0");
          tft.print(i);
        }
        else
        {
          tft.print(i);
        }
        tft.print(":");

        // Display the results, depending on 'successesful page read' or 'read error'
        if (pageRead)
        {
          // Dump the page data
          PrintHexChar(data, 4); // Display the page data on the TFT display
        }
        else
        {
          tft.println("  read error"); // Display an error message if the page read was unsuccessful
        }

        linepos += 10; // Move to the next line position for the next hex dump
        if (linepos > 220)
        {
          linepos = 0;
          horizpos = 120;
        }
        tft.setCursor(horizpos, linepos); // Set cursor position for text
      }
    } // End of UID length check for NTAG203 cards (7 bytes)

    else
    {
      tft.fillRect(0, 232, 240, 8, ST77XX_BLACK);                                      // Clear the instruction area with black color
      tft.setCursor(10, 232);                                                          // Set cursor position for text
      tft.setTextColor(ST77XX_YELLOW);                                                 // Set text color to yellow
      tft.println("This doesn't seem to be an NTAG203 tag (UUID length != 7 bytes)!"); // Display an error message if the detected card does not have a UID length of 7 bytes (not an NTAG203 card)
    }
    delay(1000); // Delay for 1 second before the next card detection attempt
  } // End of card detection check
}

void checkMode()
{

  tft.fillRect(0, 232, 240, 8, ST77XX_BLACK); // Clear the instruction area with black color
  tft.setTextSize(1);                         // Set text size to 1 for instructions
  tft.setCursor(10, 232);                     // Set cursor position for text
  tft.setTextColor(ST77XX_WHITE);             // Set text color to white for instructions

  switch (mode)
  {
  case 0:
    tft.println("mode: 0 Ready"); // Print the current mode on the display
    break;
  case 1:
    tft.println("mode: 1 Ready"); // Print the current mode on the display
    break;
  case 2:
    tft.println("mode: 2 Ready"); // Print the current mode on the display
    break;
  default:
    tft.println("mode: Unknown"); // Print an unknown mode message
  }
}
