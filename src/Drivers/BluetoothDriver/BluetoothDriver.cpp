/*
 * BluetoothDriver.cpp
 *
 *  Created on: Mar 23, 2026
 *      Author: alex
 */

#include "BluetoothDriver.h"
#include "usart.h"
#include <cctype>

BluetoothDriver* btDriver = nullptr;
extern "C"
{
// In UART interrupt handler
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    // Check that interrupt is from UART connected to HC-06
    if (huart->Instance == USART1) {  // Replace with your USART
        if (btDriver != nullptr) {
        	btDriver->handleUartRxComplete();
        }
    }
}
}

BluetoothDriver::BluetoothDriver()
	: _huart(&huart1)
	, rxInProgress(false)
{
    if (btDriver != nullptr) {
        Error_Handler(); // Only one instance allowed
    }
	btDriver = this;
    init();
}

BluetoothDriver::~BluetoothDriver()
{
    // Stop reception
    if (rxInProgress) {
        HAL_UART_AbortReceive(_huart);
    }
}

void BluetoothDriver::init()
{
    // Clear buffers
    rxHead = 0;
    rxTail = 0;
    rxRingOverflow = false;
    rxDataBuffer.clear();
    rxLineTooLong = false;
    receivedCommand.clear();
    rxInProgress = false;

    // Start asynchronous data reception
    if (HAL_UART_Receive_IT(_huart, rxBuffer, 1) != HAL_OK) {
        return;
    }
    rxInProgress = true;
}

bool BluetoothDriver::sendData(const std::string &data)
{
    if (data.empty() || data.size() > 0xFFFFu) return false;
    return HAL_UART_Transmit(_huart, (const uint8_t*)data.data(),
                             (uint16_t)data.size(), 100) == HAL_OK;
}

bool BluetoothDriver::isDataAvailable()
{
	processRx();
	return !receivedCommand.empty();
}

std::string BluetoothDriver::receiveData()
{
    processRx();
    std::string command = receivedCommand;
    receivedCommand.clear();
    return command;
}

void BluetoothDriver::handleUartRxComplete()
{
    // One byte received. This runs in the UART ISR, so keep it to a plain
    // byte copy into the ring: no heap allocation and no std::string here.
    uint8_t receivedByte = rxBuffer[0];
    uint8_t nextHead = static_cast<uint8_t>((rxHead + 1u) % RX_BUFFER_SIZE);

    if (nextHead != rxTail) {
        rxRing[rxHead] = receivedByte;
        rxHead = nextHead;
    } else {
        // Main loop is too slow or the peer sends without line endings.
        rxRingOverflow = true;
    }

    // Restart reception
    if (HAL_UART_Receive_IT(_huart, rxBuffer, 1) != HAL_OK) {
        rxInProgress = false;
    }
}

void BluetoothDriver::processRx()
{
    if (rxRingOverflow) {
        // Some bytes were dropped: throw away the buffered bytes and ignore
        // the rest of this line, so a truncated tail is not executed.
        rxRingOverflow = false;
        rxDataBuffer.clear();
        rxTail = rxHead;
        rxLineTooLong = true;
    }

    while (rxTail != rxHead) {
        char c = static_cast<char>(rxRing[rxTail]);
        rxTail = static_cast<uint8_t>((rxTail + 1u) % RX_BUFFER_SIZE);

        if (c == '\n') {
            if (!rxDataBuffer.empty() && rxDataBuffer.back() == '\r')
                rxDataBuffer.pop_back();

            if (!rxLineTooLong && !rxDataBuffer.empty()) {
                for (char &ch : rxDataBuffer) {
                    if (ch == ':' || ch == '\r')
                        break;
                    ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
                }
                receivedCommand = rxDataBuffer;
            }

            rxDataBuffer.clear();
            rxLineTooLong = false;
        } else if (rxLineTooLong) {
            // Discard until the next newline.
        } else if (rxDataBuffer.size() < MAX_COMMAND_LENGTH) {
            rxDataBuffer.push_back(c);
        } else {
            // Do not let an endless line exhaust the heap.
            rxLineTooLong = true;
            rxDataBuffer.clear();
        }
    }
}

bool BluetoothDriver::sendATCommand(const std::string &command,
		const std::string &expectedResponse)
{
    std::string response;
    if (sendCommandAndGetResponse("AT+" + command + "\r\n", response)) {
        return response.find(expectedResponse) != std::string::npos;
    }
    return false;
}

bool BluetoothDriver::sendCommandAndGetResponse(const std::string &command,
		std::string &response)
{
    // Sending command
    uint8_t* cmdData = reinterpret_cast<uint8_t*>(const_cast<char*>(command.c_str()));
    if (HAL_UART_Transmit(_huart, cmdData, command.length(), 100) != HAL_OK) {
        return false;
    }

    // Waiting for response
    uint32_t startTime = HAL_GetTick();

    while ((HAL_GetTick() - startTime) < AT_TIMEOUT) {
        processRx();
        if (!receivedCommand.empty()) { break; }
    }

    if (!receivedCommand.empty()) {
        response = receivedCommand;
        receivedCommand.clear();
        return true;
    }

    return false;
}

void BluetoothDriver::run()
{
	// Decode received bytes in the main loop, never in the UART ISR.
	processRx();

	if(receivedCommand.empty())
		return;
	notify(receivedCommand);
	receivedCommand.clear();
}
