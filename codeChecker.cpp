#include <iostream>
#include <fstream>
#include <Windows.h>
#include <string>
#include <stack>

#define MAX_OBJECTS_CAPASITY 30

// Константы типов объектов.
enum types {
	// Переменные.
	Num, Str, Char,
	// Указатели.
	pNum, pStr, pChar,
	// Массивы.
	aNum, aStr, aChar,
	// Массивы указателей.
	paNum, paStr, paChar
};
// Типы ошибок.
enum errTypes {
	NoErr, NonNumVal, NonClosedCommas, NonStrVal, NonCharVal,
	NoOpenFunBracket, NoCloseFunBracket,
	NoOpenRoundBracket, NoCloseRoundBracket,
	NoOpenSquareBracket, NoCloseSquareBracket,
	WrongCase, WrongBreak
};

using namespace std;

class CheckingStats
{
public:
	stack<string> squareBracketsStack;
	stack<string> roundBracketsStack;
	stack<string> functionBracketsStack;

	// Массив названия объектов (переменных, массивов и указателей).
	string vList[MAX_OBJECTS_CAPASITY]{};
	// Массив типов объектов.
	unsigned short vTypeList[MAX_OBJECTS_CAPASITY]{};
	// Счётчики использования объектов в файле.
	unsigned short vUsage[MAX_OBJECTS_CAPASITY]{};
	// Текущее количество объектов в массиве
	unsigned char vListIndex = 0;

	CheckingStats(string filename)
	{
		ifstream file(filename);
		if (!file.is_open())
		{
			cerr << "File is not opened" << endl;
			return;
		}
		generalCheck(file);
		file.close();
	}

	// Проверка при инициализации переменных.
	errTypes vInitCheck(ifstream& file, string& str)
	{
		unsigned short type;

		if (str == "int" || str == "float" || str == "double" || str == "bool") type = Num;
		else if (str == "string") type = Str;
		else if (str == "char") type = Char;
		else return NoErr;

		file >> str;
		// Проверка на объявление указателя.
		if (str.front() == '*') type += 3;
		// Проверка на объявление массива
		if (str.back() == ']') type += 6;
		// Проверка предпоследнего элемента, если идёт объявление, а не инициализация.
		else if (str.length() >= 2)
			if (str[str.length() - 2] == ']')
				type += 6;
		vTypeList[vListIndex] = type;

		// Если встретился конец строки - объявление переменной (массива, указателя), заносится в массив.
		if (str.back() == ';')
		{
			if (type <= Char)
				vList[vListIndex] = str.substr(0, str.length() - 1);
			else if (type <= pChar)
				vList[vListIndex] = str.substr(1, str.length() - 2);
			else if (type <= aChar)
			{
				for (int i = 0; i < str.length(); i++)
					if (str[i] == '[')
						vList[vListIndex] = str.substr(0, i);
			}
			else if (type <= paChar)
				for (int i = 0; i < str.length(); i++)
					if (str[i] == '[')
						vList[vListIndex] = str.substr(1, i - 1);
			vListIndex++;
			return NoErr;
		}
		// Иначе, указатель потока перемещается на 2 слова вперед, где предположительно должно 
		// находиться инициализированное значение переменной, после чего это значение проверяется
		// на сходимость с типом данных.
		else if (type <= Char)
		{
			vList[vListIndex] = str;
			vListIndex++;

			file >> str;
			file >> str;
			str.pop_back();
			return vTypeCheck(file, str, type);
		}
		return NoErr;
	}

	// Проверка, является ли вся строка числом.
	bool isNumber(const string& str)
	{
		for (char c : str)
			if (!isdigit(c) && c != '.')
			{
				return 0;
				break;
			}
		return 1;
	}

	// Проверяет, присваиваются ли переменным допустимые значения.
	// Тип: 0 - числовой, 1 - строковый, 2 - char.
	errTypes vTypeCheck(ifstream& file, string& str, unsigned short type)
	{
		// Проверка числовых переменных.
		if (!type && !isNumber(str))
		{
			cerr << stringNum(file, str) << ": Used non-number value on number variable" << endl;
			return NonNumVal;
		}
		// Проверка строковых переменных.
		else if (type == Str)
			// Проверка кавычек на закрытие.
			if (str.front() == '\"')
			{
				bool endFound = 0;
				if (str.back() == '\"')
					endFound = 1;
				else
					while (file >> str)
					{
						if (str.back() == ';' && str[str.length() - 2] == '\"')
						{
							endFound = 1;
							break;
						}
					}
				if (!endFound)
				{
					cerr << stringNum(file, str) << ": inverted commas wasn't closed" << endl;
					return NonClosedCommas;
				}
			}
			// Если не найдено кавычек - присваиваемое значение не является строкой.
			else
			{
				cerr << stringNum(file, str) << ": Used non-string value on string variable" << endl;
				return NonStrVal;
			}
		// Проверка char-переменных.
		else if (type == Char && (!isNumber(str) && (str.length() != 3 || str.front() != '\'' || str.back() != '\'')))
		{
			cerr << stringNum(file, str) << ": Used non-char or non-number value on char variable" << endl;
			return NonCharVal;
		}
		return NoErr;
	}

	// Поиск выражений с фигурными скобками (for, do, while, switch, if).
	errTypes functionBracketsCheck(ifstream& file, string& str)
	{
		if (str == "for" || str == "do" || str == "while" || str == "switch" || str == "if")
		{
			bool bracketFound = 0;
			functionBracketsStack.push(str);
			while (file >> str)
			{
				if (isComment(file, str)) continue;
				roundBracketsCheck(file, str);
				squareBracketsCheck(file, str);

				if (file.peek() == '\n')
				{
					if (!roundBracketsStack.empty())
					{
						cerr << stringNum(file, str) << ": " << roundBracketsStack.top() << " <- round bracket from this fragment wasn't closed " << endl;
						roundBracketsStack.pop();
					}
					if (!squareBracketsStack.empty())
					{
						cerr << stringNum(file, str) << ": " << squareBracketsStack.top() << " <- square bracket from this fragment wasn't closed" << endl;
						squareBracketsStack.pop();
					}
				}

				if (str.front() == '{')
				{
					bracketFound = 1;
					break;
				}
			}
			if (!bracketFound)
			{
				cerr << stringNum(file, str) << ": Found function word, but not opening function bracket" << endl;
				return NoOpenFunBracket;
			}
		}
		else if (str.front() == '{')
			functionBracketsStack.push("function");
		else if (str.front() == '}')
			if (!functionBracketsStack.empty())
				functionBracketsStack.pop();
			else
			{
				cerr << stringNum(file, str) << ": Found closing function bracket without opening one" << endl;
				return NoOpenFunBracket;
			}
		return NoErr;
	}

	// Поиск открывающих и закрывающих круглых скобок, работа со стеком roundBracketsStack.
	errTypes roundBracketsCheck(ifstream& file, string str)
	{
		bool bracketFound = 0;

		for (int i = 0; i < str.length(); i++)
			if (str[i] == '(')
				roundBracketsStack.push(str);
			else if (str[i] == ')')
				if (!roundBracketsStack.empty())
					roundBracketsStack.pop();
				else
				{
					cerr << stringNum(file, str) << ": " << str << " <- Found closing round bracket without opening one" << endl;
					return NoOpenRoundBracket;
				}
		return NoErr;
	}

	// Поиск открывающих и закрывающих квадратных скобок, работа со стеком squareBracketsStack.
	errTypes squareBracketsCheck(ifstream& file, string str)
	{
		bool bracketFound = 0;

		for (int i = 0; i < str.length(); i++)
			if (str[i] == '[')
				squareBracketsStack.push(str);
			else if (str[i] == ']')
				if (!squareBracketsStack.empty())
					squareBracketsStack.pop();
				else
				{
					cerr << stringNum(file, str) << ": " << str << " <- Found closing square bracket without opening one" << endl;
					return NoCloseSquareBracket;
				}
		return NoErr;
	}

	// Проверка правильности расположения case.
	errTypes checkCasePosition(ifstream& file, string& str)
	{
		string caseStr{};
		if (str.length() >= 4) caseStr = str.substr(0, 4);
			if (caseStr == "case" && (functionBracketsStack.empty() || functionBracketsStack.top() != "switch"))
			{
				cerr << stringNum(file, str) << ": Used case statement without switch" << endl;
				return WrongCase;
			}
		return NoErr;
	}

	// Проверка правильности расположения break.
	errTypes checkBreakPosition(ifstream& file, string& str)
	{
		string breakStr{};
		if (str.length() >= 5) breakStr = str.substr(0, 5);
			if (breakStr == "break" && 
				(functionBracketsStack.empty() ||
				(functionBracketsStack.top() != "for" &&
				functionBracketsStack.top() != "while" &&
				functionBracketsStack.top() != "do")))
			{
				cerr << stringNum(file, str) << ": Used break statement without cycle initialization" << endl;
				return WrongBreak;
			}
		return NoErr;
	}

	// Пропуск комментариев.
	bool isComment(ifstream& file, string& str)
	{
		if (str[0] == '/' && str[1] == '/')
		{
			string temp;
			getline(file, temp);
			return 1;
		}
		else if (str[0] == '/' && str[1] == '*')
			while (1)
			{
				string temp;
				getline(file, temp);
				if (temp.empty()) getline(file, temp);
				if (temp[temp.length() - 1] == '/' && temp[temp.length() - 2] == '*')
					return 1;
			}
		return 0;
	}

	// Возвращает номер строки в файле, в которой находится параметр str.
	int stringNum(ifstream& file, string str)
	{
		int mark = (int)file.tellg();

		file.clear();
		file.seekg(0, ios::beg);
		int retRes = 0;
		if (mark == -1)
			while (!file.eof())
			{
				string temp;
				getline(file, temp);
				retRes++;
			}
		else
			while (file.tellg() < mark)
			{
				string temp;
				getline(file, temp);
				retRes++;
			}
		file.seekg(mark, ios::beg);
		return retRes;
	}

	// Основной метод, проверяющий весь файл.
	void generalCheck(ifstream& file)
	{
		string str;
		while (file >> str)
		{
			unsigned short errorFound = 0;
			if (isComment(file, str)) continue;
			// Поиск переменных
			errorFound = vInitCheck(file, str);
			// Поиск открывающих и закрывающих скобок циклов и switch.
			if (!errorFound) errorFound = functionBracketsCheck(file, str);
			// Поиск открывающих и закрывающих круглых скобок.
			if (!errorFound) errorFound = roundBracketsCheck(file, str);
			// Поиск открывающих и закрывающих квадратных скобок.
			if (!errorFound) errorFound = squareBracketsCheck(file, str);
			// Проверка правильности положения case-ов.
			if (!errorFound) errorFound = checkCasePosition(file, str);
			// Проверка правильности положения break-ов.
			if (!errorFound) errorFound = checkBreakPosition(file, str);

			string word;
			for (int i = 0; i < str.length(); i++)
				if (isalpha(str[i]))
					word.push_back(str[i]);
				else if (str[i] == '*') continue;
				else break;

			if (!word.empty() && !errorFound)
			{
				bool wordFound = 0;
				for (int j = 0; j < vListIndex; j++)
					if (word == vList[j])
					{
						vUsage[j]++;
						wordFound = 1;
					}
				if (!wordFound && word != "break" && word != "case")
					cerr << stringNum(file, str) << ": " << str << " <- Used uninitialized statement" << endl;
			}
			// Проверка на достижение конца строки
			// и если в конце строки все открывающиеся круглые и квадратные скобки 
			// не были закрыты - вывести сообщение об ошибке
			if (file.peek() == '\n')
				if (!roundBracketsStack.empty())
				{
					cerr << stringNum(file, str) << ": " << roundBracketsStack.top() << " <- round bracket from this fragment wasn't closed " << endl;
					roundBracketsStack.pop();
				}
			if (!squareBracketsStack.empty())
			{
				cerr << stringNum(file, str) << ": " << squareBracketsStack.top() << " <- square bracket from this fragment wasn't closed" << endl;
				squareBracketsStack.pop();
			}
		}
		if (!functionBracketsStack.empty())
			cerr << stringNum(file, str) << ": " << functionBracketsStack.top() << " bracket wasn't closed" << endl;
		for (int i = 0; i < vListIndex; i++)
		{
			if (vUsage[i] <= 1)
				if (vTypeList[i] <= Char)
					cerr << vList[i] << " [variable] wasn't used" << endl;
				else if (vTypeList[i] <= pChar)
					cerr << vList[i] << " [pointer] wasn't used" << endl;
				else if (vTypeList[i] <= aChar)
					cerr << vList[i] << " [array] wasn't used" << endl;
				else if (vTypeList[i] <= paChar)
					cerr << vList[i] << " [pointers array] wasn't used" << endl;
		}
	}
};

int main()
{
	setlocale(LC_ALL, "ru-RU");
	SetConsoleOutputCP(1251);
	SetConsoleCP(1251);
	//---------------------------------------------------------	
	CheckingStats cs("test.txt");
	//---------------------------------------------------------
	std::system("pause");
	return 0;
}