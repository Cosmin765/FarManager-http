#pragma once

#include "FileBuffer.hpp"
#include "local_util.hpp"

// TODO: make all of these methods generic on an interface,
// and make the implementations specific to panels
// e.g. the editor controller will call the generic options with the class that
// implements the specified interface
bool SelectNextHash(FileBuffer* fileBuffer, bool forward = true);
