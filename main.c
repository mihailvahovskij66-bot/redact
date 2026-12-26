/* Автор: Ваховский Михаил. */
/*
 * Курсовой проект. Вариант 15: сервер авторизации.
 * Читает сообщения из input.txt, отбрасывает дубликаты в партии,
 * сохраняет уникальные записи в archive.txt и выводит статистику.
 */

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INPUT_FILE "input.txt"
#define ARCHIVE_FILE "archive.txt"
#define MAX_HOUR 23
#define MAX_MINUTE 59
#define BUFFER_SIZE 10
#define NODE_SIZE 32
#define FIELD_COUNT 5
#define ARCHIVE_PERCENT 80
#define FULL_PERCENT 100
#define ARCHIVE_LIMIT (BUFFER_SIZE * ARCHIVE_PERCENT / FULL_PERCENT)

typedef struct event {
	int h;                  
	int m;                  
	char node[NODE_SIZE];   
	int logins;             
	int failures;           
} Event;

int is_duplicate(const Event *ptrbuffer, int count, Event current);
int archive_events(const Event *ptrbuffer, int count);
int flush_buffer(const Event *ptrbuffer, int *ptrcount,
	int *ptrduplicate_count, int *ptrarchived_count);

/*
 * Читает события из текстового файла стандартной функцией fscanf.
 * Проверяет число считанных полей и допустимость значений.
 * Архивирует буфер при заполнении и после завершения чтения.
 * Параметров нет. Возвращает 0 при успехе, 1 при ошибке файла.
 */
int main(void) {
	FILE *ptrinput;             
	Event current;              
	Event buffer[BUFFER_SIZE];  
	int buffer_count = 0;       
	int received_count = 0;     
	int duplicate_count = 0;    
	int archived_count = 0;     
	int invalid_count = 0;      
	int written_count;         
	int read_count;             
	int next_char;              
	long long h, m;             
	long long logins, failures;  
	long record_start;          
	long record_end;            
	long fields_end;            
	int format_ok;              

	system("chcp 65001 > nul");
	puts("Здравствуйте!");
	puts("Программа обрабатывает записи сервера авторизации.");
	printf("Входной файл: %s\n", INPUT_FILE);

	ptrinput = fopen(INPUT_FILE, "rb");
	if (ptrinput == NULL) {
		puts("Не удалось открыть входной файл.");
		return 1;
	}

	while (1) {
		/* Пропуск пустых строк перед очередным сообщением. */
		(void)fscanf(ptrinput, " ");
		if (feof(ptrinput) || ferror(ptrinput)) {
			break;
		}
		/* Определяем границу строки, чтобы fscanf не захватил другую запись. */
		record_start = ftell(ptrinput);
		(void)fscanf(ptrinput, "%*[^\n]");
		record_end = ftell(ptrinput);
		if (record_start < 0 || record_end < 0 || ferror(ptrinput) ||
			fseek(ptrinput, record_start, SEEK_SET) != 0) {
			puts("Не удалось определить позицию во входном файле.");
			fclose(ptrinput);
			return 1;
		}

		read_count = fscanf(ptrinput,
			"%11lld:%11lld%*[ \t]%31[^ \t\r\n]%*[ \t]%11lld%*[ \t]%11lld",
			&h, &m, current.node, &logins, &failures);

		fields_end = ftell(ptrinput);
		if (fields_end < 0) {
			puts("Не удалось проверить границу сообщения.");
			fclose(ptrinput);
			return 1;
		}
		if (ferror(ptrinput)) {
			break;
		}
		format_ok = read_count == FIELD_COUNT && fields_end <= record_end;
		if (format_ok) {
			while (fields_end < record_end) {
				next_char = fgetc(ptrinput);
				fields_end++;
				if (next_char != ' ' && next_char != '\t' &&
					next_char != '\r') {
					format_ok = 0;
					break;
				}
			}
		}
		if (ferror(ptrinput)) {
			break;
		}

		/* Переходим к следующей строке даже при неправильном формате. */
		if (fseek(ptrinput, record_end, SEEK_SET) != 0) {
			puts("Не удалось перейти к следующему сообщению.");
			fclose(ptrinput);
			return 1;
		}
		(void)fgetc(ptrinput);
		if (ferror(ptrinput)) {
			break;
		}
		if (!format_ok) {
			invalid_count++;
			puts("Неверный формат сообщения.");
			continue;
		}

		if (h < 0 || h > MAX_HOUR || m < 0 || m > MAX_MINUTE ||
			logins < 0 || logins > INT_MAX ||
			failures < 0 || failures > INT_MAX) {
			invalid_count++;
			puts("Недопустимые значения сообщения.");
			continue;
		}

		current.h = (int)h;
		current.m = (int)m;
		current.logins = (int)logins;
		current.failures = (int)failures;

		buffer[buffer_count] = current;
		buffer_count++;
		received_count++;
		printf("Записей в буфере: %d из %d\n", buffer_count, BUFFER_SIZE);
		if (buffer_count >= ARCHIVE_LIMIT) {
			written_count = flush_buffer(buffer, &buffer_count,
				&duplicate_count, &archived_count);
			if (written_count < 0) {
				puts("Не удалось записать данные в архив.");
				fclose(ptrinput);
				return 1;
			}
			printf("В архив записано записей: %d\n", written_count);
		}
	}

	if (ferror(ptrinput)) {
		puts("Не удалось прочитать входной файл.");
		fclose(ptrinput);
		return 1;
	}
	if (fclose(ptrinput) == EOF) {
		puts("Не удалось закрыть входной файл.");
		return 1;
	}

	written_count = flush_buffer(buffer, &buffer_count,
		&duplicate_count, &archived_count);
	if (written_count < 0) {
		puts("Не удалось сохранить оставшиеся записи в архив.");
		return 1;
	}
	if (written_count > 0) {
		puts("Оставшиеся записи сохранены в архив.");
	}

	printf("Получено записей: %d\n", received_count);
	printf("Отброшено дубликатов: %d\n", duplicate_count);
	printf("Записано в архив: %d\n", archived_count);
	printf("Некорректных сообщений: %d\n", invalid_count);
	return 0;
}

/*
 * Проверяет запись current среди count записей массива ptrbuffer.
 * Возвращает 1, если совпадают имя узла и число неудачных попыток
 * входа. Если совпадений нет, возвращает 0.
 */
int is_duplicate(const Event *ptrbuffer, int count, Event current) {
	int i;

	for (i = 0; i < count; i++) {
		if (strcmp(ptrbuffer[i].node, current.node) == 0 &&
			ptrbuffer[i].failures == current.failures) {
			return 1;
		}
	}

	return 0;
}

/*
 * Отбирает уникальные записи среди count элементов массива ptrbuffer.
 * Сохраняет первое событие для каждого сочетания узла и числа неудачных
 * попыток входа. Дописывает результат в файл archive.txt.
 * Возвращает число записанных событий или -1 при ошибке работы с файлом.
 */
int archive_events(const Event *ptrbuffer, int count) {
	Event unique_events[BUFFER_SIZE];
	int unique_count = 0;
	FILE *ptrarchive;
	int i;

	for (i = 0; i < count; i++) {
		if (is_duplicate(unique_events, unique_count, ptrbuffer[i]) == 0) {
			unique_events[unique_count] = ptrbuffer[i];
			unique_count++;
		}
	}

	ptrarchive = fopen(ARCHIVE_FILE, "a");
	if (ptrarchive == NULL) {
		return -1;
	}

	for (i = 0; i < unique_count; i++) {
		if (fprintf(ptrarchive, "%02d:%02d %s %d %d\n",
			unique_events[i].h, unique_events[i].m, unique_events[i].node,
			unique_events[i].logins, unique_events[i].failures) < 0) {
			fclose(ptrarchive);
			return -1;
		}
	}

	if (fclose(ptrarchive) == EOF) {
		return -1;
	}

	return unique_count;
}

/*
 * Архивирует записи из ptrbuffer. Указатель ptrcount задаёт их количество.
 * После успеха обновляет счётчики по указателям ptrduplicate_count
 * и ptrarchived_count и сбрасывает количество записей в буфере до нуля.
 * Возвращает число записанных событий, 0 для пустого буфера,
 * -1 при ошибке архивации.
 */
int flush_buffer(const Event *ptrbuffer, int *ptrcount,
	int *ptrduplicate_count, int *ptrarchived_count) {
	int written_count;

	if (*ptrcount == 0) {
		return 0; 
	}

	written_count = archive_events(ptrbuffer, *ptrcount);
	if (written_count < 0) {
		return -1;
	}

	*ptrduplicate_count += *ptrcount - written_count;
	*ptrarchived_count += written_count;
	*ptrcount = 0;
	return written_count;
}
