#ifndef ARDUINO_MSGS_HPP
#define  ARDUINO_MSGS_HPP

void send_start_lap();
void send_end_lap(unsigned long time);
void send_obstacle_detected(int distance);
void send_line_lost();
void send_ping(unsigned long time);
void send_init_line_search();
void send_line_found();
void send_visible_line(float value);
void wait_connected();


#endif // ARDUINO_MSGS_HPP
