#include "flash_storage.h"
#include <cassert>
#include <limits>

static SimpleNNModel good{};
static SimpleNNModel replacement{};

static UploadStatus send(const SimpleNNModel& model, uint32_t classes, bool corruptCrc = false) {
    const auto* bytes = reinterpret_cast<const uint8_t*>(&model);
    beginModelUpload(sizeof(model), classes);
    for (uint32_t offset = 0; offset < sizeof(model);) {
        uint16_t length = sizeof(model) - offset > 155 ? 155 : sizeof(model) - offset;
        assert(receiveModelChunk(bytes + offset, length, offset));
        offset += length;
    }
    return finalizeModelUpload(calculateCrc32(bytes, sizeof(model)) ^ (corruptCrc ? 1 : 0));
}

static void assertOriginal() {
    assert(hasStoredModel());
    assert(getStoredSimpleNNModel()->hiddenWeights[0] == 0.25f);
    assert(strcmp(getStoredModelLabel(0), "Wave") == 0);
}

int main() {
    initFlashStorage();
    assert(!hasStoredModel());
    good.magic = SIMPLE_NN_MAGIC;
    good.inputSize = NN_INPUT_SIZE;
    good.hiddenSize = NN_HIDDEN_SIZE;
    good.numClasses = 2;
    strcpy(good.labels[0], "Wave");
    strcpy(good.labels[1], "Idle");
    good.hiddenWeights[0] = 0.25f;
    assert(send(good, 2) == STATUS_SUCCESS);
    assertOriginal();

    replacement = good;
    replacement.hiddenWeights[0] = 0.75f;
    assert(send(replacement, 2, true) == STATUS_ERROR_CRC);
    assertOriginal();
    replacement.magic = 0;
    assert(send(replacement, 2) == STATUS_ERROR_FORMAT);
    assertOriginal();
    replacement = good;
    assert(send(replacement, 3) == STATUS_ERROR_FORMAT);
    assertOriginal();
    memset(replacement.labels[0], 'X', LABEL_MAX_LEN);
    assert(send(replacement, 2) == STATUS_ERROR_FORMAT);
    assertOriginal();
    replacement = good;
    replacement.hiddenWeights[0] = std::numeric_limits<float>::infinity();
    assert(send(replacement, 2) == STATUS_ERROR_FORMAT);
    assertOriginal();

    beginModelUpload(sizeof(good), 2);
    assert(!receiveModelChunk(reinterpret_cast<const uint8_t*>(&good), 155, UINT32_MAX));
    assertOriginal();
    beginModelUpload(sizeof(good), 2);
    assert(receiveModelChunk(reinterpret_cast<const uint8_t*>(&good), 155, 0));
    cancelModelUpload();
    assert(finalizeModelUpload(0) == STATUS_ERROR_FORMAT);
    assertOriginal();

    replacement = good;
    replacement.hiddenWeights[0] = 0.75f;
    assert(send(replacement, 2) == STATUS_SUCCESS);
    assert(getStoredSimpleNNModel()->hiddenWeights[0] == 0.75f);
    initFlashStorage();
    assert(!hasStoredModel()); // Deliberately RAM-only until persistence is designed.
}
