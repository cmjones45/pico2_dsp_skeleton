#include "control_queue.h"

queue_t control_queue;
queue_t display_queue;

void control_queue_init(void) {
    queue_init(&control_queue, sizeof(ControlCommand), 32);
    queue_init(&display_queue, sizeof(DisplaySnapshot), 2);
}

bool send_control_command(ControlCommand command) {
    return queue_try_add(&control_queue, &command);
}

bool receive_control_command(ControlCommand *command) {
    return queue_try_remove(&control_queue, command);
}

bool send_display_snapshot(const DisplaySnapshot *snapshot) {
    return queue_try_add(&display_queue, snapshot);
}

bool receive_display_snapshot(DisplaySnapshot *snapshot) {
    return queue_try_remove(&display_queue, snapshot);
}