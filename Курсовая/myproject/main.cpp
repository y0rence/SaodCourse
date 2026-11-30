#include <iconv.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "db.h"

#define SHANNON_MAX_SYMBOLS 256
#define SHANNON_CODE_MAX 64
#define SHANNON_PACKED_FILE "testBase2.shannon"

typedef struct {
    unsigned char sym;
    long long count;
    double prob;
    char code[SHANNON_CODE_MAX];
    int len;
} ShannonSymbol;

#define PAGE_SIZE 20
#define FIO_COL 32
#define POS_COL 25

void rtrim(char *s) {
    int len = (int)strlen(s);
    while (len > 0 && s[len - 1] == ' ')
        len--;
    s[len] = '\0';
}

void cp866_to_utf8(const char *src, char *dst, int dst_size) {
    iconv_t cd = iconv_open("UTF-8", "CP866");

    size_t inbytesleft = strlen(src);
    size_t outbytesleft = dst_size - 1;
    char *inbuf = (char *)src;
    char *outbuf = dst;

    iconv(cd, &inbuf, &inbytesleft, &outbuf, &outbytesleft);
    *outbuf = '\0';

    iconv_close(cd);
}

void utf8_to_cp866(const char *src, char *dst, int dst_size) {
    iconv_t cd = iconv_open("CP866", "UTF-8");

    size_t inbytesleft = strlen(src);
    size_t outbytesleft = dst_size - 1;
    char *inbuf = (char *)src;
    char *outbuf = dst;

    iconv(cd, &inbuf, &inbytesleft, &outbuf, &outbytesleft);
    *outbuf = '\0';

    iconv_close(cd);
}

int my_strcmp(const char *a, const char *b) {
    int i = 0;

    while (a[i] != '\0' && b[i] != '\0') {
        if (a[i] != b[i])
            return a[i] - b[i];
        i++;
    }
    return a[i] - b[i];
}

int my_strstr(const char *text, const char *pattern) {
    int i, j;

    for (i = 0; text[i] != '\0'; i++) {
        j = 0;
        while (pattern[j] != '\0' && text[i + j] == pattern[j])
            j++;

        if (pattern[j] == '\0')
            return i;
    }

    return -1;
}

int get_day(const char *birth) {
    return (birth[0] - '0') * 10 + (birth[1] - '0');
}

int get_month(const char *birth) {
    return (birth[3] - '0') * 10 + (birth[4] - '0');
}

int get_year(const char *birth) {
    return (birth[6] - '0') * 10 + (birth[7] - '0');
}

int cmp_workers(Worker *a, Worker *b) {
    int y1 = get_year(a->birth), y2 = get_year(b->birth);
    if (y1 != y2)
        return y1 - y2;

    int m1 = get_month(a->birth), m2 = get_month(b->birth);
    if (m1 != m2)
        return m1 - m2;

    int d1 = get_day(a->birth), d2 = get_day(b->birth);
    if (d1 != d2)
        return d1 - d2;

    return my_strcmp(a->fio, b->fio);
}

Worker *load_database(const char *filename, int *count) {
    FILE *f = fopen(filename, "rb");
    if (f == NULL) {
        *count = 0;
        return NULL;
    }

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    int record_size = FIO_LEN + (int)sizeof(short) + POS_LEN + BIRTH_LEN;
    int n = (int)(size / record_size);

    Worker *db = (Worker *)malloc(n * sizeof(Worker));

    int i;
    for (i = 0; i < n; i++) {
        fread(db[i].fio, 1, FIO_LEN, f);
        db[i].fio[FIO_LEN] = '\0';

        fread(&db[i].dept, sizeof(short), 1, f);

        fread(db[i].position, 1, POS_LEN, f);
        db[i].position[POS_LEN] = '\0';

        fread(db[i].birth, 1, BIRTH_LEN, f);
        db[i].birth[BIRTH_LEN] = '\0';

        rtrim(db[i].fio);
        rtrim(db[i].position);
    }

    fclose(f);
    *count = n;
    return db;
}

void swap_ptr(Worker **a, Worker **b) {
    Worker *t = *a;
    *a = *b;
    *b = t;
}

void quick_sort_hoare(Worker **idx, int L, int R) {
    Worker *x = idx[(L + R) / 2];
    int i = L, j = R;

    do {
        while (cmp_workers(idx[i], x) < 0)
            i++;
        while (cmp_workers(idx[j], x) > 0)
            j--;

        if (i <= j) {
            swap_ptr(&idx[i], &idx[j]);
            i++;
            j--;
        }
    } while (i <= j);

    if (L < j)
        quick_sort_hoare(idx, L, j);
    if (i < R)
        quick_sort_hoare(idx, i, R);
}

int utf8_len(const char *s) {
    int len = 0;
    int i;

    for (i = 0; s[i] != '\0'; i++)
        if (((unsigned char)s[i] & 0xC0) != 0x80)
            len++;

    return len;
}

void print_padded(const char *s, int width) {
    int len = utf8_len(s);
    int i;

    printf("%s", s);
    for (i = len; i < width; i++)
        printf(" ");
}

void print_header(void) {
    printf("%3s | ", "#");
    print_padded("ФИО сотрудника", FIO_COL);
    printf(" | %4s | ", "Отд");
    print_padded("Должность", POS_COL);
    printf(" | %s\n", "Дата рожд.");

    printf("----+");
    for (int i = 0; i < FIO_COL + 2; i++)
        printf("-");
    printf("+------+");
    for (int i = 0; i < POS_COL + 2; i++)
        printf("-");
    printf("+-----------\n");
}

void print_worker(int num, Worker *w) {
    char fio_utf8[128];
    char pos_utf8[128];

    cp866_to_utf8(w->fio, fio_utf8, sizeof(fio_utf8));
    cp866_to_utf8(w->position, pos_utf8, sizeof(pos_utf8));

    printf("%3d | ", num);
    print_padded(fio_utf8, FIO_COL);
    printf(" | %4d | ", w->dept);
    print_padded(pos_utf8, POS_COL);
    printf(" | %s\n", w->birth);
}

void flush_stdin(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF)
        ;
}

struct TNode;
void search_tree_by_fio(struct TNode *root);
void build_tree_from_records(Worker **idx, int n);

void view_pages(Worker **idx, int n, const char *title, const char *key_info,
                struct TNode *search_root = NULL, int allow_tree_build = 0) {
    int pages = (n + PAGE_SIZE - 1) / PAGE_SIZE;
    int page = 0;

    while (1) {
        int start = page * PAGE_SIZE;
        int end = start + PAGE_SIZE;
        if (end > n)
            end = n;

        printf("\n%s\n", title);
        if (key_info[0] != '\0')
            printf("%s\n", key_info);
        print_header();

        int i;
        for (i = start; i < end; i++)
            print_worker(i + 1, idx[i]);

        if (search_root != NULL)
            printf("\nf - поиск по ФИО в дереве, n - вперёд, p - назад, q - выход: ");
        else if (allow_tree_build)
            printf("\nz - построить ДБД из найденных записей, n - вперёд, p - назад, "
                   "q - выход: ");
        else
            printf("\nn - вперёд, p - назад, q - выход: ");

        int cmd = getchar();
        flush_stdin();

        if (cmd == 'q' || cmd == 'Q' || cmd == EOF)
            break;
        if ((cmd == 'f' || cmd == 'F') && search_root != NULL) {
            search_tree_by_fio(search_root);
            continue;
        }
        if ((cmd == 'z' || cmd == 'Z') && allow_tree_build) {
            build_tree_from_records(idx, n);
            continue;
        }
        if ((cmd == 'n' || cmd == 'N') && page + 1 < pages)
            page++;
        if ((cmd == 'p' || cmd == 'P') && page > 0)
            page--;
    }
}

struct QueueNode {
    Worker *rec;
    QueueNode *next;
};

struct Queue {
    QueueNode *head;
    QueueNode *tail;
};

void queue_init(Queue *q) {
    q->head = NULL;
    q->tail = NULL;
}

void queue_push(Queue *q, Worker *rec) {
    QueueNode *p = (QueueNode *)malloc(sizeof(QueueNode));
    p->rec = rec;
    p->next = NULL;

    if (q->head != NULL)
        q->tail->next = p;
    else
        q->head = p;

    q->tail = p;
}

int queue_count(Queue *q) {
    int count = 0;
    QueueNode *p = q->head;

    while (p != NULL) {
        count++;
        p = p->next;
    }

    return count;
}

void queue_free(Queue *q) {
    QueueNode *p = q->head;

    while (p != NULL) {
        QueueNode *next = p->next;
        free(p);
        p = next;
    }

    q->head = NULL;
    q->tail = NULL;
}

void show_queue_result(Queue *q, const char *title, const char *not_found_msg,
                       int allow_tree_build = 0) {
    int count = queue_count(q);

    if (count == 0) {
        printf("%s\n", not_found_msg);
        queue_free(q);
        return;
    }

    printf("Найдено записей: %d\n", count);

    Worker **q_idx = (Worker **)malloc(count * sizeof(Worker *));
    QueueNode *node = q->head;
    int i = 0;
    while (node != NULL) {
        q_idx[i] = node->rec;
        i++;
        node = node->next;
    }

    view_pages(q_idx, count, title, "", NULL, allow_tree_build);

    free(q_idx);
    queue_free(q);
}

Worker **binary_search_year(Worker **idx, int n, int year) {
    Worker **lo = idx;
    Worker **hi = idx + n - 1;

    while (lo <= hi) {
        Worker **mid = lo + (hi - lo) / 2;
        int y = get_year((*mid)->birth);

        if (y == year)
            return mid;

        if (y < year)
            lo = mid + 1;
        else
            hi = mid - 1;
    }

    return NULL;
}

void search_by_date(Worker **idx, int n) {
    char line[64];

    printf("\nПример: год (46), месяц и год (08 46) или день, месяц "
           "и год (08 03 46)\n");
    printf("Введите дату рождения для поиска: ");

    fgets(line, sizeof(line), stdin);

    int v1 = -1, v2 = -1, v3 = -1;
    int parts = sscanf(line, "%d %d %d", &v1, &v2, &v3);

    int year, month, day;

    if (parts == 1) {
        year = v1;
        month = -1;
        day = -1;
    } else if (parts == 2) {
        month = v1;
        year = v2;
        day = -1;
    } else if (parts == 3) {
        day = v1;
        month = v2;
        year = v3;
    } else {
        printf("Не понял ввод - нужно ввести от 1 до 3 чисел.\n");
        return;
    }

    Worker **pos = binary_search_year(idx, n, year);

    if (pos == NULL) {
        printf("Записей с годом рождения %02d не найдено.\n", year);
        return;
    }

    Worker **first = pos;
    while (first > idx && get_year((*(first - 1))->birth) == year)
        first--;

    Worker **last = pos;
    while (last < idx + n - 1 && get_year((*(last + 1))->birth) == year)
        last++;

    Queue q;
    queue_init(&q);

    Worker **p;
    for (p = first; p <= last; p++) {
        Worker *w = *p;
        if (month != -1 && get_month(w->birth) != month)
            continue;
        if (day != -1 && get_day(w->birth) != day)
            continue;

        queue_push(&q, w);
    }

    char title[64];
    if (parts == 1)
        snprintf(title, sizeof(title), "Очередь: год рождения %02d", year);
    else if (parts == 2)
        snprintf(title, sizeof(title), "Очередь: месяц %02d, год %02d", month, year);
    else
        snprintf(title, sizeof(title), "Очередь: дата рождения %02d-%02d-%02d", day, month, year);

    show_queue_result(&q, title, "Записей с такой датой рождения не найдено.", 1);
}

struct TNode {
    Worker *rec;
    TNode *Left;
    TNode *Right;
    int Balance;
};

struct TStats {
    int size;
    long sum;
    int height;
    long depth_sum;
};

int VR, HR;
TNode *TRoot = NULL;

void tree_add(Worker *rec, TNode **p) {
    if (*p == NULL) {
        *p = (TNode *)malloc(sizeof(TNode));
        (*p)->rec = rec;
        (*p)->Left = NULL;
        (*p)->Right = NULL;
        (*p)->Balance = 0;
        VR = 1;
    } else if (my_strcmp(rec->fio, (*p)->rec->fio) < 0) {
        tree_add(rec, &(*p)->Left);
        if (VR) {
            if ((*p)->Balance == 0) {
                TNode *q = (*p)->Left;
                (*p)->Left = q->Right;
                q->Right = *p;
                *p = q;
                q->Balance = 1;
                VR = 0;
                HR = 1;
            } else {
                (*p)->Balance = 0;
                HR = 1;
            }
        } else {
            HR = 0;
        }
    } else {
        tree_add(rec, &(*p)->Right);
        if (VR) {
            (*p)->Balance = 1;
            VR = 0;
            HR = 1;
        } else if (HR) {
            if ((*p)->Balance > 0) {
                TNode *q = (*p)->Right;
                (*p)->Right = q->Left;
                (*p)->Balance = 0;
                q->Balance = 0;
                q->Left = *p;
                *p = q;
                VR = 1;
                HR = 0;
            } else {
                HR = 0;
            }
        }
    }
}

void tree_insert(Worker *rec) {
    VR = 1;
    HR = 1;
    tree_add(rec, &TRoot);
}

int tree_count(TNode *p) {
    if (p == NULL)
        return 0;
    return 1 + tree_count(p->Left) + tree_count(p->Right);
}

void tree_collect(TNode *p, Worker **out, int *k) {
    if (p == NULL)
        return;
    tree_collect(p->Left, out, k);
    out[*k] = p->rec;
    (*k)++;
    tree_collect(p->Right, out, k);
}

int surname_equals(const char *fio, const char *surname) {
    char current_surname[FIO_LEN + 1];
    int i = 0;
    while (fio[i] != '\0' && fio[i] != ' ' && i < FIO_LEN) {
        current_surname[i] = fio[i];
        i++;
    }
    current_surname[i] = '\0';
    return my_strcmp(current_surname, surname) == 0;
}

void tree_find_fio(TNode *p, const char *query, Queue *q, int surname_only) {
    if (p == NULL)
        return;
    tree_find_fio(p->Left, query, q, surname_only);
    if (surname_only) {
        if (surname_equals(p->rec->fio, query))
            queue_push(q, p->rec);
    } else if (my_strcmp(p->rec->fio, query) == 0) {
        queue_push(q, p->rec);
    }
    tree_find_fio(p->Right, query, q, surname_only);
}

void search_tree_by_fio(TNode *root) {
    char line[128];
    char query_cp866[128];
    char title[192];
    int mode;

    printf("\n1 - поиск по полному ФИО\n");
    printf("2 - поиск только по фамилии\n");
    printf("Выберите способ поиска: ");
    mode = getchar();
    flush_stdin();
    if (mode != '1' && mode != '2') {
        printf("Неизвестный способ поиска.\n");
        return;
    }

    if (mode == '1')
        printf("Введите полное ФИО: ");
    else
        printf("Введите фамилию: ");
    if (fgets(line, sizeof(line), stdin) == NULL)
        return;

    int len = (int)strlen(line);
    if (len > 0 && line[len - 1] == '\n')
        line[len - 1] = '\0';
    if (line[0] == '\0') {
        printf("Пустой запрос.\n");
        return;
    }

    utf8_to_cp866(line, query_cp866, sizeof(query_cp866));
    Queue q;
    queue_init(&q);
    tree_find_fio(root, query_cp866, &q, mode == '2');

    if (mode == '1')
        snprintf(title, sizeof(title), "ДБД: поиск по полному ФИО \"%s\"", line);
    else
        snprintf(title, sizeof(title), "ДБД: поиск по фамилии \"%s\"", line);
    show_queue_result(&q, title, "В дереве нет записей по заданному запросу.");
}

void tree_stats(TNode *p, int depth, TStats *st) {
    if (p == NULL)
        return;
    st->size++;
    st->sum += get_year(p->rec->birth);
    if (depth > st->height)
        st->height = depth;
    st->depth_sum += depth;
    tree_stats(p->Left, depth + 1, st);
    tree_stats(p->Right, depth + 1, st);
}

void tree_print_report(TNode *root) {
    TStats st = {0, 0, 0, 0};
    tree_stats(root, 1, &st);

    printf("размер:            %d\n", st.size);
    printf("контрольная сумма: %ld\n", st.sum);
    printf("высота:            %d\n", st.height);
    printf("средняя высота:    %.2f\n", (double)st.depth_sum / st.size);
}

void tree_free(TNode *p) {
    if (p == NULL)
        return;
    tree_free(p->Left);
    tree_free(p->Right);
    free(p);
}

void build_tree_from_records(Worker **idx, int n) {
    TRoot = NULL;

    int i;
    for (i = 0; i < n; i++)
        tree_insert(idx[i]);

    int count = tree_count(TRoot);
    Worker **arr = (Worker **)malloc(count * sizeof(Worker *));
    int k = 0;
    tree_collect(TRoot, arr, &k);

    printf("\nВ дереве записей: %d\n", count);
    view_pages(arr, count, "ДБД по ФИО из результатов поиска по дате: обход слева направо", "",
               TRoot);

    free(arr);
    tree_print_report(TRoot);
    tree_free(TRoot);
    TRoot = NULL;
}

void build_tree_by_fio(Worker **idx, int n) {
    char line[128];
    char query_cp866[128];

    printf("\nПример: Иванов (часть ФИО - по найденным записям построим ДБД "
           "по ФИО)\n");
    printf("Введите ФИО для поиска: ");

    fgets(line, sizeof(line), stdin);

    int len = (int)strlen(line);
    if (len > 0 && line[len - 1] == '\n')
        line[len - 1] = '\0';

    utf8_to_cp866(line, query_cp866, sizeof(query_cp866));

    Queue q;
    queue_init(&q);

    int i;
    for (i = 0; i < n; i++)
        if (my_strstr(idx[i]->fio, query_cp866) != -1)
            queue_push(&q, idx[i]);

    if (queue_count(&q) == 0) {
        printf("Записей с ФИО \"%s\" не найдено.\n", line);
        queue_free(&q);
        return;
    }

    TRoot = NULL;
    QueueNode *node = q.head;
    while (node != NULL) {
        tree_insert(node->rec);
        node = node->next;
    }
    queue_free(&q);

    int count = tree_count(TRoot);
    Worker **arr = (Worker **)malloc(count * sizeof(Worker *));
    int k = 0;
    tree_collect(TRoot, arr, &k);

    printf("В дереве записей: %d\n", count);
    view_pages(arr, count, "ДБД: обход слева направо (ключ - ФИО)", "", TRoot);
    free(arr);
    tree_print_report(TRoot);

    tree_free(TRoot);
    TRoot = NULL;
}

long read_whole_file(const char *filename, unsigned char **out) {
    FILE *f = fopen(filename, "rb");
    if (f == NULL) {
        return -1;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size <= 0) {
        fclose(f);
        return -1;
    }
    unsigned char *buf = (unsigned char *)malloc((size_t)size);
    if (buf == NULL) {
        fclose(f);
        return -1;
    }
    if (fread(buf, 1, (size_t)size, f) != (size_t)size) {
        free(buf);
        fclose(f);
        return -1;
    }
    fclose(f);
    *out = buf;
    return size;
}

void shannon_count_symbols(const unsigned char *buf, long size, ShannonSymbol *tab, int *count) {
    long long freq[SHANNON_MAX_SYMBOLS];
    memset(freq, 0, sizeof(freq));
    long i;
    for (i = 0; i < size; i++) {
        freq[buf[i]]++;
    }
    int k = 0;
    int s;
    for (s = 0; s < SHANNON_MAX_SYMBOLS; s++) {
        if (freq[s] > 0) {
            tab[k].sym = (unsigned char)s;
            tab[k].count = freq[s];
            tab[k].prob = (double)freq[s] / (double)size;
            tab[k].len = 0;
            tab[k].code[0] = '\0';
            k++;
        }
    }
    *count = k;
}

int shannon_compare(const void *a, const void *b) {
    const ShannonSymbol *x = (const ShannonSymbol *)a;
    const ShannonSymbol *y = (const ShannonSymbol *)b;
    if (x->prob < y->prob) {
        return 1;
    }
    if (x->prob > y->prob) {
        return -1;
    }
    return (int)x->sym - (int)y->sym;
}

void shannon_build_codes(ShannonSymbol *tab, int count) {
    double q = 0.0;
    int i;
    for (i = 0; i < count; i++) {
        int len = (int)ceil(-log(tab[i].prob) / log(2.0));
        if (len < 1) {
            len = 1;
        }
        if (len >= SHANNON_CODE_MAX) {
            len = SHANNON_CODE_MAX - 1;
        }
        long long code = (long long)(q * pow(2.0, len));
        long long limit = 1LL << len;
        if (code >= limit) {
            code = limit - 1;
        }
        int b;
        for (b = 0; b < len; b++) {
            tab[i].code[b] = ((code >> (len - 1 - b)) & 1) ? '1' : '0';
        }
        tab[i].code[len] = '\0';
        tab[i].len = len;
        q += tab[i].prob;
    }
}

void shannon_symbol_text(unsigned char sym, char *out, int out_size) {
    if (sym < 32 || sym == 32 || sym == 127) {
        snprintf(out, out_size, "0x%02X", sym);
        return;
    }
    if (sym < 127) {
        snprintf(out, out_size, "%c", sym);
        return;
    }
    char src[2];
    src[0] = (char)sym;
    src[1] = '\0';
    cp866_to_utf8(src, out, out_size);
    if (out[0] == '\0') {
        snprintf(out, out_size, "0x%02X", sym);
    }
}

int utf8_cells(const char *s) {
    int cells = 0;
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        if ((*p & 0xC0) != 0x80)
            cells++;
        p++;
    }
    return cells;
}

void shannon_print_table(const ShannonSymbol *tab, int count) {
    int max_code = 14;
    int i;
    for (i = 0; i < count; i++) {
        if (tab[i].len > max_code)
            max_code = tab[i].len;
    }
    int h_sym = 10 - utf8_cells("Символ");
    int h_prob = 16 - utf8_cells("Вероятность");
    int h_code = max_code - utf8_cells("Кодовое слово");
    if (h_sym < 0)
        h_sym = 0;
    if (h_prob < 0)
        h_prob = 0;
    if (h_code < 0)
        h_code = 0;
    printf("%3s | %s%*s | %s%*s | %s%*s | %s\n", "#", "Символ", h_sym, "", "Вероятность", h_prob,
           "", "Кодовое слово", h_code, "", "Длина");
    for (i = 0; i < count; i++) {
        char text[16];
        shannon_symbol_text(tab[i].sym, text, (int)sizeof(text));
        int pad = 10 - utf8_cells(text);
        if (pad < 0)
            pad = 0;
        printf("%3d | %s%*s | %-16.8f | %-*s | %d\n", i + 1, text, pad, "", tab[i].prob, max_code,
               tab[i].code, tab[i].len);
    }
}

double shannon_entropy(const ShannonSymbol *tab, int count) {
    double h = 0.0;
    int i;
    for (i = 0; i < count; i++) {
        if (tab[i].prob > 0.0) {
            h -= tab[i].prob * (log(tab[i].prob) / log(2.0));
        }
    }
    return h;
}

double shannon_avg_length(const ShannonSymbol *tab, int count) {
    double len = 0.0;
    int i;
    for (i = 0; i < count; i++) {
        len += tab[i].prob * (double)tab[i].len;
    }
    return len;
}

double shannon_kraft_sum(const ShannonSymbol *tab, int count) {
    double kraft = 0.0;
    int i;
    for (i = 0; i < count; i++) {
        kraft += pow(2.0, -(double)tab[i].len);
    }
    return kraft;
}

long shannon_encode(const unsigned char *buf, long size, const ShannonSymbol *tab, int count,
                    const char *outname) {
    int index[SHANNON_MAX_SYMBOLS];
    int i;
    for (i = 0; i < SHANNON_MAX_SYMBOLS; i++) {
        index[i] = -1;
    }
    for (i = 0; i < count; i++) {
        index[tab[i].sym] = i;
    }
    long long total_bits = 0;
    long j;
    for (j = 0; j < size; j++) {
        int k = index[buf[j]];
        if (k >= 0) {
            total_bits += tab[k].len;
        }
    }
    long packed_size = (total_bits + 7) / 8;
    unsigned char *out = (unsigned char *)malloc((size_t)packed_size + 1);
    if (out == NULL) {
        return -1;
    }
    long out_pos = 0;
    unsigned char acc = 0;
    int nbits = 0;
    for (j = 0; j < size; j++) {
        int k = index[buf[j]];
        if (k < 0) {
            continue;
        }
        const ShannonSymbol *s = &tab[k];
        for (i = 0; i < s->len; i++) {
            acc = (unsigned char)((acc << 1) | (s->code[i] - '0'));
            nbits++;
            if (nbits == 8) {
                out[out_pos++] = acc;
                nbits = 0;
                acc = 0;
            }
        }
    }
    if (nbits > 0) {
        acc = (unsigned char)(acc << (8 - nbits));
        out[out_pos++] = acc;
    }
    FILE *f = fopen(outname, "wb");
    if (f == NULL) {
        free(out);
        return -1;
    }
    fwrite(out, 1, (size_t)out_pos, f);
    fclose(f);
    free(out);
    return out_pos;
}

void run_shannon_encoding(const char *filename, const char *outname) {
    unsigned char *buf = NULL;
    long size = read_whole_file(filename, &buf);
    if (size < 0) {
        printf("Файл %s не прочитан.\n", filename);
        return;
    }
    ShannonSymbol *tab = (ShannonSymbol *)malloc(sizeof(ShannonSymbol) * SHANNON_MAX_SYMBOLS);
    if (tab == NULL) {
        free(buf);
        return;
    }
    int count = 0;
    shannon_count_symbols(buf, size, tab, &count);
    qsort(tab, (size_t)count, sizeof(ShannonSymbol), shannon_compare);
    shannon_build_codes(tab, count);

    printf("\nКод Шеннона: %s, %ld байт, уникальных символов: %d\n", filename, size, count);
    shannon_print_table(tab, count);

    double kraft = shannon_kraft_sum(tab, count);
    double entropy = shannon_entropy(tab, count);
    double avg = shannon_avg_length(tab, count);
    double redundancy = avg > 0.0 && entropy > 0.0 ? (avg - entropy) / entropy : 0.0;

    printf("\nНеравенство Крафта: сумма 2^-l = %.10f %s\n", kraft,
           kraft <= 1.0000000001 ? "<= 1, выполнено" : "> 1, НЕ ВЫПОЛНЕНО");
    printf("Энтропия исходного файла: H = %.6f бит/символ\n", entropy);
    printf("Средняя длина кодового слова: L = %.6f бит/символ\n", avg);
    printf("Избыточность кода: R = (L - H) / H = %.6f\n", redundancy);

    long packed = shannon_encode(buf, size, tab, count, outname);
    if (packed < 0) {
        printf("Файл %s не записан.\n", outname);
    } else {
        long long total_bits = 0;
        int i;
        for (i = 0; i < count; i++) {
            total_bits += tab[i].count * (long long)tab[i].len;
        }
        printf("Закодировано: %lld бит = %ld байт (было %ld байт)\n", total_bits, packed, size);
        printf("Коэффициент сжатия: %.4f\n", (double)size / (double)packed);
        printf("Упакованная база записана в %s\n", outname);
    }
    free(tab);
    free(buf);
}

int main(void) {
    int n;
    Worker *db = load_database(DB_FILE, &n);

    if (db == NULL) {
        printf("Файл %s не найден.\n", DB_FILE);
        return 1;
    }

    printf("Загружено записей: %d\n", n);
    Worker **idx_orig = (Worker **)malloc(n * sizeof(Worker *));
    Worker **idx_sorted = (Worker **)malloc(n * sizeof(Worker *));

    int i;
    for (i = 0; i < n; i++) {
        idx_orig[i] = &db[i];
        idx_sorted[i] = &db[i];
    }

    int sorted = 0;

    while (1) {
        printf("\n1 - посмотреть базу до сортировки\n");
        printf("2 - посмотреть базу после сортировки (метод Хоара)\n");
        printf("3 - поиск по дате рождения (год / месяц+год / день+месяц+год)\n");
        printf("4 - ДБД: дерево по ФИО из записей поиска по ФИО\n");
        printf("5 - кодирование базы: код Шеннона (E=2)\n");
        printf("0 - выход\n");
        printf("Выбор: ");

        int choice = getchar();
        flush_stdin();

        if (choice == '0' || choice == EOF)
            break;

        if (choice == '1') {
            view_pages(idx_orig, n, "До сортировки", "");
        } else if (choice == '2') {
            if (!sorted) {
                quick_sort_hoare(idx_sorted, 0, n - 1);
                sorted = 1;
            }
            view_pages(idx_sorted, n, "После сортировки",
                       "Ключ сортировки (по порядку): 1) год рождения -> "
                       "2) месяц рождения -> 3) день рождения -> 4) ФИО "
                       "(если дата рождения совпадает)");
        } else if (choice == '3') {
            if (!sorted) {
                quick_sort_hoare(idx_sorted, 0, n - 1);
                sorted = 1;
            }
            search_by_date(idx_sorted, n);
        } else if (choice == '4') {
            build_tree_by_fio(idx_sorted, n);
        } else if (choice == '5') {
            run_shannon_encoding(DB_FILE, SHANNON_PACKED_FILE);
        }
    }

    free(idx_orig);
    free(idx_sorted);
    free(db);

    return 0;
}
