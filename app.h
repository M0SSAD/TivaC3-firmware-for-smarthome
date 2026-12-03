#ifndef APP_H
#define APP_H

// Application layer: owns the system state, the Bluetooth protocol
// (commands, ACKs, TEMP/DOOR/ALARM messages) and the alarm logic.
void App_Init(void);   // initializes every module
void App_Task(void);   // one pass of the main loop; call it forever from main()

#endif
