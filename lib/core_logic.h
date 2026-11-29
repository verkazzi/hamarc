#pragma once

#include "parser.h"

bool CreateArchive(const OptionStruct& opt);

bool ListArchive(const OptionStruct& opt);

bool ExtractArchive(const OptionStruct& opt);

bool AppendToArchive(const OptionStruct& opt);

bool DeleteFromArchive(const OptionStruct& opt);

bool ConcatenateArchives(const OptionStruct& opt);