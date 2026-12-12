#include <stdint.h>
#include "korax/capture.h"
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size){
    if (size < 1) return 0;

    ble_adv_frame_t frame = {0};
    frame.adv_len = data[0];

    size_t n = size - 1;
    if (n > BLE_ADV_MAX_SIZE){
        n = BLE_ADV_MAX_SIZE;
    }

    memcpy(frame.adv_data, data + 1, n);

    uint8_t rid_msg[RID_MSG_SIZE];
    uint8_t msg_counter;
    ble_rid_extraction(&frame, rid_msg, &msg_counter);
    return 0;
}
