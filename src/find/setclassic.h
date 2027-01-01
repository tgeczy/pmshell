/*
 * SETCLASSIC.H
 *   The settings of the Control Panel, as the shell lists them. From
 *   Windows Vista on that is a list of all its tasks, with more words to
 *   find each one by; before that it is what stands in the Control Panel.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "setlist.h"

/* Adds them to the list; for a thread that has COM. */
void SetClassic_Read(SETLIST *psl);
