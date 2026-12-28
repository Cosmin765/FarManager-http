#pragma once

#include "FileBuffer.hpp"
#include "local_util.hpp"

bool SelectNextHash(FileBuffer* fileBuffer, bool forward = true);
bool ExpandSelection(FileBuffer* fileBuffer, bool skipIfSelected = true);
string GetSelectedText(FileBuffer* fileBuffer);
