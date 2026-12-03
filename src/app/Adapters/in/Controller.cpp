/*
 * Controller.cpp
 *
 *  Created on: Feb 2, 2026
 *      Author: alex
 */

#include "Controller.h"

#include <memory.h>
#include "stm32f1xx_hal.h"
#include "../../Entities/Converter.h"

Controller::Controller(InputBoundary *input)
{
	this->input = input;
}

Controller::~Controller()
{

}

void Controller::fieldStatus(Fields &fields)
{
	if (!isInit)
	{
		internFields = fields;
		input->setFields(internFields);
		isInit = true;
		return;
	}

	const uint32_t curTic = HAL_GetTick();

	if (curTic - lastMove < 100) // ms
		return;

	// Report at most one changed square per window. Sending all changes at
	// once makes a normal move look like the destination was pressed before
	// the source was released (the loop runs in board order, not in the
	// order the player moved). A release is preferred over a press, because
	// the piece is always lifted before it is put down.
	int changed = -1;
	bool isDown = false;

	for (int i = 0; i < 64; i++)
	{
		Fields::FieldState state = fields.getField(i);
		if (internFields.getField(i) == state)
			continue;

		if (state == Fields::none)
		{
			changed = i;
			isDown = false;
			break; // a release always comes first
		}

		if (changed < 0)
		{
			changed = i;
			isDown = true;
		}
	}

	if (changed < 0)
		return;

	std::string s = Converter::convert(changed);
//	fields.getField(changed) != Fields::none ? printf("%s is down\n", s.c_str()) : printf("%s is up\n", s.c_str());
	input->figureMove(s, changed, isDown);
	internFields.setField(changed, fields.getField(changed));
	lastMove = curTic;
}
