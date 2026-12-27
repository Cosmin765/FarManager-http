#include "file_buffer_util.hpp"


bool SelectNextHash(FileBuffer* fileBuffer, bool forward)
{
	intptr_t currentPos = fileBuffer->GetCurrentLinePosition();

	intptr_t validStart = currentPos, validEnd = currentPos;
	intptr_t CurLine = fileBuffer->GetCurrentLineNo();

	auto found_hash = [&]() { return validEnd - validStart >= 32; };

	do
	{
		const auto& lineOpt = fileBuffer->GetLineString(CurLine);
		if (!lineOpt.has_value())
			return false;

		string line = lineOpt.value();

		const auto& selectionOpt = fileBuffer->GetSelection(CurLine);

		if (forward)
		{
			if (selectionOpt.has_value())
				validStart = selectionOpt.value().second;

			if (validStart < line.size() && IsHexadecimal(line[validStart]))
			{
				// if cursor is on the hash, move it at the beginning
				while (validStart > 0 && IsHexadecimal(line[validStart]))
					--validStart;
			}
			validEnd = validStart;

			while (validEnd < line.size())
			{
				if (IsHexadecimal(line[validEnd]))
				{
					++validEnd;
				}
				else
				{
					if (found_hash())
						break;
					++validEnd;
					validStart = validEnd;
				}
			}

			if (found_hash())
				break;

			++CurLine;
			validStart = validEnd = 0;
		}
		else
		{
			if (validEnd == -1)
				validEnd = line.size() - 1;
			else if (selectionOpt.has_value())
				validEnd = selectionOpt.value().first;

			if (validEnd > 0 && IsHexadecimal(line[validEnd - 1]))
			{
				// if cursor is on the hash, move it at the end
				while (validEnd < line.size() && IsHexadecimal(line[validEnd]))
					++validEnd;
			}
			validStart = validEnd;

			while (validStart > 0)
			{
				if (IsHexadecimal(line[validStart - 1]))
				{
					--validStart;
				}
				else
				{
					if (found_hash())
						break;
					--validStart;
					validEnd = validStart;
				}
			}

			if (found_hash())
				break;

			--CurLine;
			validEnd = -1;  // set it to the end of the previous line
		}
	}
	while (CurLine >= 0);

	if (!found_hash())
		return false;

	fileBuffer->SetSelection(CurLine, validStart, validEnd - validStart, 1);
	fileBuffer->SetPosition(CurLine, forward ? validEnd : validStart);

	return true;
}
