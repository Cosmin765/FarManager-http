#include "file_buffer_util.hpp"


bool SelectNextHash(FileBuffer* fileBuffer, bool forward)
{
	intptr_t currentPos = fileBuffer->GetCurrentLinePosition();

	intptr_t validStart = currentPos, validEnd = currentPos;
	intptr_t CurLine = fileBuffer->GetCurrentLineNo();
	intptr_t InitialLine = CurLine;

	auto found_hash = [&]() { return validEnd - validStart >= 32; };

	uint64_t lastProgressReport = 0;
	intptr_t linesCount = fileBuffer->GetLinesCount();

	auto screen = PsInfo.SaveScreen(0, 0, -1, -1);

	do
	{
		const auto& lineOpt = fileBuffer->GetLineString(CurLine);
		if (!lineOpt.has_value())
			break;

		const string_view& line = lineOpt.value();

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

		// report progress
		uint64_t now = PsInfo.FSF->FarClock();
		if (now - lastProgressReport > 500000)
		{
			// update taskbar
			ProgressValue pv = { sizeof(ProgressValue) };
			pv.Completed = forward ? CurLine - InitialLine : InitialLine - CurLine;
			pv.Total = forward ? linesCount - InitialLine : InitialLine;
			PsInfo.AdvControl(&MainGuid, ACTL_SETPROGRESSVALUE, 0, &pv);

			// display progress
			string msg = std::format(L"Searching hash {} / {} lines [{:.2f}%]", pv.Completed, pv.Total, 100 * (float)pv.Completed / pv.Total);

			const wchar_t* MsgItems[]{ TEXT(""), msg.c_str() };
			PsInfo.Message(&MainGuid, &DldInfoMsg, 0, TEXT("HashSearchProgress"), MsgItems, std::size(MsgItems), 0);

			lastProgressReport = now;
		}
	}
	while (CurLine >= 0);

	PsInfo.RestoreScreen(screen);
	PsInfo.AdvControl(&MainGuid, ACTL_SETPROGRESSSTATE, TBPS_NOPROGRESS, {});

	if (!found_hash())
		return false;

	fileBuffer->SetPosition(CurLine, forward ? validEnd : validStart);
	fileBuffer->SetSelection(CurLine, validStart, validEnd - validStart, 1);

	return true;
}


bool ExpandSelection(FileBuffer* fileBuffer, bool skipIfSelected)
{
	intptr_t CurLine = fileBuffer->GetCurrentLineNo();
	auto lineOpt = fileBuffer->GetLineString(CurLine);
	if (!lineOpt.has_value())
		return false;

	if (fileBuffer->GetSelection(CurLine).has_value() && skipIfSelected)
		return false;

	intptr_t CurPos = fileBuffer->GetCurrentLinePosition();
	intptr_t start = CurPos;

	auto skip_whitespace = [&](intptr_t _start)
		{
			while (_start < (*lineOpt).size() && iswspace((*lineOpt)[_start]))
				++_start;
			return _start;
		};

	start = skip_whitespace(start);

	if (CurPos >= (*lineOpt).size())
	{
		start = 0;
		++CurLine;

		lineOpt = fileBuffer->GetLineString(CurLine);
		if (!lineOpt.has_value())
			return false;
		start = skip_whitespace(start);
	}

	intptr_t end = start;

	auto valid_char = [](wchar_t c) { return iswalnum(c) || c == L'_'; };

	if (valid_char((*lineOpt)[start]))
	{
		while (start > 0 && valid_char((*lineOpt)[start - 1]))
			--start;

		while (end < (*lineOpt).size() - 1 && valid_char((*lineOpt)[end + 1]))
			++end;
	}

	fileBuffer->SetPosition(CurLine, end + 1);
	fileBuffer->SetSelection(CurLine, start, end - start + 1);

	return true;
}


string GetSelectedText(FileBuffer* fileBuffer)
{
	intptr_t CurLine = fileBuffer->GetCurrentLineNo();
	std::unordered_map<std::intptr_t, int> lineNumbers = { { CurLine, 0 } };

	string selectedText;

	while (lineNumbers.size() > 0)
	{
		auto [stringNumber, direction] = *lineNumbers.begin();
		lineNumbers.erase(lineNumbers.begin());

		const auto& lineOpt = fileBuffer->GetLineString(stringNumber, true);
		const auto& selectionOpt = fileBuffer->GetSelection(stringNumber);

		if (!lineOpt.has_value() || !selectionOpt.has_value())
			continue;

		// extract line selection
		const string_view& line = lineOpt.value();
		string lineSelection;
		if ((*selectionOpt).second >= 0)
		{
			intptr_t length = (*selectionOpt).second - (*selectionOpt).first;
			lineSelection = line.substr((*selectionOpt).first, length);
		}
		else
		{
			lineSelection = line.substr((*selectionOpt).first);
		}

		// figure out where to add the line content
		if (direction == -1)
			selectedText = lineSelection + selectedText;
		else if (direction == 1 || direction == 0)
			selectedText = selectedText + lineSelection;

		// traverse adjacent lines if needed
		if ((direction == -1 || direction == 0) && stringNumber > 0)
			lineNumbers.insert({ stringNumber - 1, -1 });
		if ((direction == 1 || direction == 0))
			lineNumbers.insert({ stringNumber + 1, 1 });
	}

	return selectedText;
}
