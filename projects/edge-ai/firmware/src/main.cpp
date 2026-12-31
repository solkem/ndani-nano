/**
 * Ndani Nano Edge AI - Arduino Firmware
 *
 * Complete BLE machine learning system for gesture recognition
 * Supports Arduino Nano 33 BLE Sense Rev1 (LSM9DS1) and Rev2 (BMI270)
 *
 * Features:
 * - Over-the-air model upload via BLE
 * - Runtime model storage in RAM (lost on power cycle)
 * - Real-time inference with SimpleNN
 */

#include "config.h"
#include "flash_storage.h"
#include "inference.h"
#include "sensor_reader.h"
#include <ArduinoBLE.h>

// ============================================================================
// GLOBAL STATE
// ============================================================================
SensorReader *sensor = nullptr;
uint8_t currentMode = MODE_COLLECT;
uint32_t sampleIntervalMs = 1000 / DEFAULT_SAMPLE_RATE_HZ;
unsigned long lastSampleTime = 0;


// Statistics
uint32_t uptimeSeconds = 0;
uint32_t totalSamples = 0;
uint32_t inferenceCount = 0;
unsigned long lastUptimeUpdate = 0;

// Device name (unique per device)
char deviceName[DEVICE_NAME_MAX_LEN];

// ============================================================================
// DEVICE ID FUNCTIONS
// ============================================================================

/**
 * Get unique device identifier from nRF52840 hardware registers
 * Returns a 4-character hex string derived from the chip's unique ID
 */
void getUniqueDeviceId(char *buffer, size_t len) {
  // nRF52840 has two 32-bit device ID registers in FICR
  // We combine them to create a unique identifier
  uint32_t id0 = NRF_FICR->DEVICEID[0];
  uint32_t id1 = NRF_FICR->DEVICEID[1];

  // XOR them together and take the lower 16 bits for a short ID
  uint16_t shortId = (uint16_t)((id0 ^ id1) & 0xFFFF);

  snprintf(buffer, len, "%04X", shortId);
}

/**
 * Build the unique device name: "NdaniEdgeAI-XXXX"
 */

/*
DEPRECATED FOR NOW
void buildDeviceName() {
   char uniqueId[8];
   getUniqueDeviceId(uniqueId, sizeof(uniqueId));
   snprintf(deviceName, sizeof(deviceName), "%s-%s", DEVICE_NAME_PREFIX,
uniqueId);
}
*/

/**
 * Build the unique device name: "NdaniEdgeAI-N" (friendly) or
 * "NdaniEdgeAI-XXXX" (fallback)
 */
void buildDeviceName() {
  char uniqueId[8];
  getUniqueDeviceId(uniqueId, sizeof(uniqueId));
  // Convert hex string back to uint16 for table lookup
  uint16_t hwId = (uint16_t)strtoul(uniqueId, nullptr, 16);

  // Check lookup table for a friendly classroom number
  for (size_t i = 0; i < DEVICE_MAP_SIZE; i++) {
    if (DEVICE_MAP[i].classroomNum != 0 && DEVICE_MAP[i].hexId == hwId) {
      snprintf(deviceName, sizeof(deviceName), "%s-%u", DEVICE_NAME_PREFIX,
               DEVICE_MAP[i].classroomNum);
      return;
    }
  }
  // Fallback: use raw hex ID for unknown boards
  snprintf(deviceName, sizeof(deviceName), "%s-%s", DEVICE_NAME_PREFIX,
           uniqueId);
}

// ============================================================================
// BLE SERVICE & CHARACTERISTICS
// ============================================================================
BLEService edgeService(SERVICE_UUID);

// Mode: 0=Collect, 1=Inference
BLEByteCharacteristic modeChar(MODE_CHAR_UUID, BLERead | BLEWrite);

// Sensor data: 17-byte packets with CRC
BLECharacteristic sensorChar(SENSOR_CHAR_UUID, BLERead | BLENotify, 17);

// Inference results: [class, confidence%, status_flags, reserved]
BLECharacteristic inferenceChar(INFERENCE_CHAR_UUID, BLERead | BLENotify, 4);

// Device info: firmware version, chip type, stats (24 bytes - extended)
BLECharacteristic deviceInfoChar(DEVICE_INFO_UUID, BLERead, 24);

// Config: [sample_rate_hz (uint16), window_size (uint16)]
BLECharacteristic configChar(CONFIG_CHAR_UUID, BLERead | BLEWrite, 4);

// Model upload: variable length chunks (max 244 bytes per write)
// Format: [cmd(1)] [offset(4)] [data(up to 239)]
// Commands: 0x01=start, 0x02=chunk, 0x03=finish, 0x04=cancel
BLECharacteristic modelUploadChar(MODEL_UPLOAD_UUID,
                                  BLEWrite, 244);

// Model status: [state(1), progress(1), status_code(1), reserved(1)]
BLECharacteristic modelStatusChar(MODEL_STATUS_UUID, BLERead | BLENotify, 4);

// ============================================================================
// MODEL UPLOAD STATE
// ============================================================================
static uint32_t uploadExpectedSize = 0;
static uint32_t uploadExpectedCrc = 0;
static uint8_t uploadNumClasses = 0;
static unsigned long lastUploadActivity = 0;

static uint32_t readU32LE(const uint8_t *bytes) {
  return ((uint32_t)bytes[0]) | ((uint32_t)bytes[1] << 8) |
         ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

// ============================================================================
// DEVICE INFO PACKET BUILDER
// ============================================================================
void updateDeviceInfo() {
  uint8_t info[24];

  info[0] = FIRMWARE_VERSION_MAJOR;
  info[1] = FIRMWARE_VERSION_MINOR;
  info[2] = sensor->getChipType();
  info[3] = 255; // Battery (255 = USB powered, no battery monitoring)

  // Window size
  uint16_t windowSize = WINDOW_SIZE;
  memcpy(&info[4], &windowSize, 2);

  // Sample rate
  uint16_t sampleRate = DEFAULT_SAMPLE_RATE_HZ;
  memcpy(&info[6], &sampleRate, 2);

  // Uptime in seconds
  memcpy(&info[8], &uptimeSeconds, 4);

  // Total samples collected
  memcpy(&info[12], &totalSamples, 4);

  // Inference count
  memcpy(&info[16], &inferenceCount, 4);

  // Model status: 1 byte (0=no model, 1=model loaded)
  info[20] = hasStoredModel() ? 1 : 0;

  // Stored model size (3 bytes, little-endian, up to 16MB)
  uint32_t modelSize = hasStoredModel() ? getStoredModelSize() : 0;
  info[21] = modelSize & 0xFF;
  info[22] = (modelSize >> 8) & 0xFF;
  info[23] = (modelSize >> 16) & 0xFF;

  deviceInfoChar.writeValue(info, 24);
}

// ============================================================================
// MODEL UPLOAD STATUS UPDATE
// ============================================================================
void updateModelStatus(UploadState state, uint8_t progress,
                       UploadStatus status) {
  uint8_t statusData[4];
  statusData[0] = (uint8_t)state;
  statusData[1] = progress;
  statusData[2] = (uint8_t)status;
  statusData[3] = 0; // Reserved
  modelStatusChar.writeValue(statusData, 4);
}

// ============================================================================
// MODEL UPLOAD HANDLER
// ============================================================================
void handleModelUpload() {
  if (!modelUploadChar.written())
    return;

  lastUploadActivity = millis();
  int len = modelUploadChar.valueLength();
  if (len < 1)
    return;

  const uint8_t *data = modelUploadChar.value();
  uint8_t cmd = data[0];

  switch (cmd) {
  case 0x01: { // START: [cmd(1), size(4), crc32(4), numClasses(1), labels...]
    if (len < 10) {
      updateModelStatus(UPLOAD_ERROR, 0, STATUS_ERROR_FORMAT);
      return;
    }

    uploadExpectedSize = readU32LE(&data[1]);
    uploadExpectedCrc = readU32LE(&data[5]);
    uploadNumClasses = data[9];

    DEBUG_PRINT("Model upload starting: ");
    DEBUG_PRINT(uploadExpectedSize);
    DEBUG_PRINT(" bytes, ");
    DEBUG_PRINT(uploadNumClasses);
    DEBUG_PRINTLN(" classes");
    char startBuf[128];
    sprintf(startBuf,
            "START crc bytes raw: %02X %02X %02X %02X -> parsed 0x%08lX",
            data[5], data[6], data[7], data[8], (unsigned long)uploadExpectedCrc);
    DEBUG_PRINTLN(startBuf);

    if (uploadExpectedSize != sizeof(SimpleNNModel) || uploadNumClasses < 1 || uploadNumClasses > NN_MAX_CLASSES) {
      cancelModelUpload();
      updateModelStatus(UPLOAD_ERROR, 0, STATUS_ERROR_SIZE);
      return;
    }

    beginModelUpload(uploadExpectedSize, uploadNumClasses);

    // Parse class labels from remaining bytes (bounds-checked)
    int offset = 10;
    for (int i = 0; i < uploadNumClasses; i++) {
      if (offset >= len) {
        cancelModelUpload();
        updateModelStatus(UPLOAD_ERROR, 0, STATUS_ERROR_FORMAT);
        return;
      }
      // Find null terminator within remaining buffer
      int remaining = len - offset;
      const void *term = memchr(&data[offset], '\0', remaining);
      if (!term) {
        // Label not null-terminated — reject to prevent OOB read
        DEBUG_PRINTLN("Label not null-terminated, rejecting");
        cancelModelUpload();
        updateModelStatus(UPLOAD_ERROR, 0, STATUS_ERROR_FORMAT);
        return;
      }
      int labelLen = (const uint8_t *)term - &data[offset];
      char safeLabel[LABEL_MAX_LEN] = {0};
      int copyLen = labelLen < (LABEL_MAX_LEN - 1) ? labelLen : (LABEL_MAX_LEN - 1);
      memcpy(safeLabel, &data[offset], copyLen);
      setModelLabel(i, safeLabel);
      offset += labelLen + 1;
    }

    updateModelStatus(UPLOAD_RECEIVING, 0, STATUS_RECEIVING);
    break;
  }

  case 0x02: { // CHUNK: [cmd(1), offset(4), data(N)]
    if (len < 5) {
      updateModelStatus(UPLOAD_ERROR, 0, STATUS_ERROR_FORMAT);
      return;
    }

    uint32_t offset = readU32LE(&data[1]);
    uint16_t chunkLen = len - 5;

    if (!receiveModelChunk(&data[5], chunkLen, offset)) {
      updateModelStatus(UPLOAD_ERROR, getUploadProgress(), STATUS_ERROR_FORMAT);
      return;
    }

    updateModelStatus(UPLOAD_RECEIVING, getUploadProgress(), STATUS_RECEIVING);
    break;
  }

  case 0x03: { // FINISH: [cmd(1)]
    DEBUG_PRINTLN("Finalizing model upload...");
    updateModelStatus(UPLOAD_RECEIVING, 100, STATUS_VALIDATING);

    UploadStatus result = finalizeModelUpload(uploadExpectedCrc);

    if (result == STATUS_SUCCESS) {
      DEBUG_PRINTLN("Model saved! Reloading into SimpleNN...");
      updateModelStatus(UPLOAD_COMPLETE, 100, STATUS_SAVING);

      // Reload the model into SimpleNN inference engine
      if (reloadModel()) {
        resetInferenceWindow();
        digitalWrite(LED_BUILTIN, LOW);
        updateModelStatus(UPLOAD_COMPLETE, 100, STATUS_SUCCESS);
        updateDeviceInfo(); // Update device info with new model status
        DEBUG_PRINTLN("SimpleNN model reload successful!");
      } else {
        updateModelStatus(UPLOAD_ERROR, 100, STATUS_ERROR_FORMAT);
        DEBUG_PRINTLN("SimpleNN model reload failed!");
      }
    } else {
      updateModelStatus(UPLOAD_ERROR, 100, result);
    }
    break;
  }

  case 0x04: { // CANCEL: [cmd(1)]
    DEBUG_PRINTLN("Model upload cancelled");
    cancelModelUpload();
    uploadExpectedSize = 0;
    uploadExpectedCrc = 0;
    uploadNumClasses = 0;
    updateModelStatus(UPLOAD_IDLE, 0, STATUS_READY);
    break;
  }

  default:
    DEBUG_PRINT("Unknown upload command: ");
    DEBUG_PRINTLN(cmd);
    break;
  }
}

// ============================================================================
// SETUP
// ============================================================================
void setup() {
  // Initialize serial for debugging
  Serial.begin(115200);
  delay(1000); // Wait for serial connection
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  DEBUG_PRINTLN("=================================");
  DEBUG_PRINTLN("Ndani Nano Edge AI v1.2");
  DEBUG_PRINTLN("=================================");

  // Initialize sensor
  DEBUG_PRINT("Initializing sensor... ");
  sensor = createSensorReader();
  if (!sensor->begin()) {
    DEBUG_PRINTLN("FAILED!");
    DEBUG_PRINTLN("ERROR: Sensor initialization failed!");
    DEBUG_PRINTLN("Check: 1) Correct board selected");
    DEBUG_PRINTLN("       2) Correct #define (LSM9DS1 or BMI270)");
    while (1) {
      delay(1000); // Halt on sensor failure
    }
  }
  DEBUG_PRINTLN("OK");
  DEBUG_PRINT("Detected: ");
  DEBUG_PRINTLN(sensor->getChipName());

  // Initialize inference engine
  DEBUG_PRINT("Setting up inference... ");
  if (!setupInference()) {
    DEBUG_PRINTLN("FAILED!");
  } else {
    DEBUG_PRINTLN("OK");
  }

  // Initialize BLE
  DEBUG_PRINT("Starting BLE... ");
  if (!BLE.begin()) {
    DEBUG_PRINTLN("FAILED!");
    while (1)
      delay(1000);
  }
  DEBUG_PRINTLN("OK");

  // Generate unique device name from hardware ID
  buildDeviceName();

  // Set device name (unique per Arduino!)
  BLE.setLocalName(deviceName);
  BLE.setDeviceName(deviceName);

  DEBUG_PRINT("Device name: ");
  DEBUG_PRINTLN(deviceName);

  // Configure service and characteristics
  BLE.setAdvertisedService(edgeService);

  edgeService.addCharacteristic(modeChar);
  edgeService.addCharacteristic(sensorChar);
  edgeService.addCharacteristic(inferenceChar);
  edgeService.addCharacteristic(deviceInfoChar);
  edgeService.addCharacteristic(configChar);
  edgeService.addCharacteristic(modelUploadChar);
  edgeService.addCharacteristic(modelStatusChar);

  BLE.addService(edgeService);

  // Set initial values
  modeChar.writeValue(currentMode);
  updateDeviceInfo();

  uint8_t configData[4];
  uint16_t rate = DEFAULT_SAMPLE_RATE_HZ;
  uint16_t window = WINDOW_SIZE;
  memcpy(&configData[0], &rate, 2);
  memcpy(&configData[2], &window, 2);
  configChar.writeValue(configData, 4);

  // Start advertising
  BLE.advertise();

  DEBUG_PRINTLN("=================================");
  DEBUG_PRINTLN("Ready! Waiting for connection...");
  DEBUG_PRINTLN("=================================");
}

// ============================================================================
// MAIN LOOP
// ============================================================================
// Initial classroom demonstration: built-in LED only; no external actuator.
// First class is the target, and an Idle label is never an action.
static bool firstClassIsAction() {
  const char *label = getStoredModelLabel(0);
  return !(strlen(label) == 4 &&
    (label[0] == 'I' || label[0] == 'i') &&
    (label[1] == 'D' || label[1] == 'd') &&
    (label[2] == 'L' || label[2] == 'l') &&
    (label[3] == 'E' || label[3] == 'e'));
}

void loop() {
  static bool wasConnected = false;
  static unsigned long lastPredictionTime = 0;
  const unsigned long now = millis();
  BLE.poll();
  const bool connected = BLE.connected();

  if (connected != wasConnected) {
    if (connected) {
      updateDeviceInfo();
    } else {
      // Abandoned transfer must not suspend local inference or replace a model.
      if (getUploadState() == UPLOAD_RECEIVING) cancelModelUpload();
      resetInferenceWindow();
      digitalWrite(LED_BUILTIN, LOW);
      BLE.advertise();
    }
    wasConnected = connected;
  }

  if (now - lastUptimeUpdate >= 1000) {
    uptimeSeconds += (now - lastUptimeUpdate) / 1000;
    lastUptimeUpdate = now;
  }

  if (connected) {
    if (modeChar.written()) {
      const uint8_t requested = modeChar.value();
      if (requested == MODE_COLLECT || requested == MODE_INFERENCE) {
        currentMode = requested;
        resetInferenceWindow();
        digitalWrite(LED_BUILTIN, LOW);
        updateDeviceInfo();
      }
    }
    handleModelUpload();
  }

  if (getUploadState() == UPLOAD_RECEIVING && millis() - lastUploadActivity > 10000) {
    cancelModelUpload();
    if (connected) updateModelStatus(UPLOAD_ERROR, 0, STATUS_ERROR_FORMAT);
  }
  if (getUploadState() == UPLOAD_RECEIVING) {
    resetInferenceWindow();
    digitalWrite(LED_BUILTIN, LOW);
    delay(1);
    return;
  }

  // If samples stop arriving, fail off rather than leave the output latched.
  if (now - lastPredictionTime > 1000) digitalWrite(LED_BUILTIN, LOW);

  // Collect mode needs a central; inference mode continues whenever powered.
  if ((connected || currentMode == MODE_INFERENCE) &&
      now - lastSampleTime >= sampleIntervalMs) {
    lastSampleTime = now;
    SensorPacket packet;
    if (sensor->read(packet)) {
      totalSamples++;
      if (currentMode == MODE_COLLECT) {
        if (connected) sensorChar.writeValue((uint8_t *)&packet, sizeof(packet));
      } else if (currentMode == MODE_INFERENCE) {
        addSample(packet.ax, packet.ay, packet.az, packet.gx, packet.gy, packet.gz);
        if (isWindowReady()) {
          float confidence = 0;
          const int prediction = runInference(&confidence);
          if (prediction >= 0) {
            lastPredictionTime = now;
            digitalWrite(LED_BUILTIN, prediction == 0 &&
              confidence >= 0.80f && firstClassIsAction() ? HIGH : LOW);
            inferenceCount++;
            if (connected) {
              uint8_t result[4] = {(uint8_t)prediction, (uint8_t)(confidence * 100),
                                   INFERENCE_STATUS_NONE, 0};
              inferenceChar.writeValue(result, 4);
            }
          } else {
            digitalWrite(LED_BUILTIN, LOW);
            if (connected && !isModelLoaded()) {
              uint8_t result[4] = {INFERENCE_PREDICTION_NO_MODEL, 0,
                                   INFERENCE_STATUS_NO_MODEL, 0};
              inferenceChar.writeValue(result, 4);
            }
          }
          slideWindow();
        }
      }
    }
  }
  delay(1);
}
