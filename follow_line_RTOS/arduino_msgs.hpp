#ifndef ARDUINO_MSGS_HPP
#define  ARDUINO_MSGS_HPP

// // --------------------- ES DEBUG LUEGO HAY QUE BORRARLO -------------------
// #include <stdint.h>
// // -------------------------------------------------------------------------

void send_start_lap();
void send_end_lap(unsigned long time);
void send_obstacle_detected(int distance);
void send_line_lost();
void send_ping(unsigned long time);
void send_init_line_search();
void send_line_found();
void send_visible_line(float value);
// // --------------------- ES DEBUG LUEGO HAY QUE BORRARLO -------------------
// void send_debug_stack(const char* task, uint16_t free_stack, uint16_t total_stack);
// // -------------------------------------------------------------------------
void wait_connected();


#endif // ARDUINO_MSGS_HPP