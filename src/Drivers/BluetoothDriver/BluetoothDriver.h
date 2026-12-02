/*
 * BluetoothDriver.h
 *
 *  Created on: Mar 23, 2026
 *      Author: alex
 */

#ifndef BLUETOOTHDRIVER_BLUETOOTHDRIVER_H_
#define BLUETOOTHDRIVER_BLUETOOTHDRIVER_H_

#include "main.h"
#include <string>
#include "Publisher.h"

class BluetoothDriver : protected Publisher{
public:
	BluetoothDriver();
	virtual ~BluetoothDriver();


	void run();
    bool sendData(const std::string& data);
    bool isDataAvailable();
    void handleUartRxComplete();

private:
    UART_HandleTypeDef* _huart;	// UART for HC-06
    uint8_t rxBuffer[1];       	// One byte for HAL_UART_Receive_IT

    // Single-producer/single-consumer ring between the UART ISR and the main
    // loop. The ISR only copies raw bytes here: no heap, no std::string.
    static constexpr uint16_t RX_BUFFER_SIZE = 128; // must be <= 256
    static_assert(RX_BUFFER_SIZE <= 256, "ring indices are uint8_t");
    volatile uint8_t rxRing[RX_BUFFER_SIZE];
    volatile uint8_t rxHead = 0;        // written by ISR
    volatile uint8_t rxTail = 0;        // written by main loop
    volatile bool    rxRingOverflow = false;

    // Main-context only
    std::string rxDataBuffer;	// Accumulated data buffer
    bool rxLineTooLong = false; // Current line exceeded MAX_COMMAND_LENGTH
    bool rxInProgress;         	// Reception in progress flag
    std::string receivedCommand;// Received command

    // Buffers for AT command work
    static constexpr uint16_t AT_TIMEOUT = 500;  // AT command timeout (ms)
    static constexpr uint16_t MAX_COMMAND_LENGTH = 128;

    void init();
    void processRx();
    std::string receiveData();

    bool sendATCommand(const std::string& command, const std::string& expectedResponse);
    bool sendCommandAndGetResponse(const std::string& command, std::string& response);

	// Publisher methods
	virtual void notify(const std::string &message) override
	{
		std::list<Listener *>::iterator iterator = listListeners.begin();
		while (iterator != listListeners.end()) {
		  (*iterator)->message(message);
		  ++iterator;
		}
	}
public:
	virtual void attach(Listener *listener) override
	{
		listListeners.push_back(listener);
	}

};

#endif /* BLUETOOTHDRIVER_BLUETOOTHDRIVER_H_ */
