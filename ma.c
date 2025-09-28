#include "ma.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

/** DEFINICJE ABY ZAPOBIEC "MAGICZNYM LICZBOM" **/

#define PASS 0
#define FAIL -1
#define BLOCK_SIZE 64

/** OPERACJE NA BITACH **/

// Podmienia k-ty bit w ciągu "dest" na l-ty bit z ciągu "from".
void podmien_bity(uint64_t *dest, size_t k,
                  const uint64_t *from, size_t l) {
    // Oblicza pozycję bloku i bitu w bloku.
    size_t dest_id  = k / BLOCK_SIZE;
    size_t dest_bit = k % BLOCK_SIZE;
    size_t from_id  = l / BLOCK_SIZE;
    size_t from_bit = l % BLOCK_SIZE;

    // Zeruje docelowy bit.
    dest[dest_id] &= ~((uint64_t)1 << dest_bit);

    // Znajduje sygnał na który ma zamienić.
    uint64_t bit_value = (from[from_id] >> from_bit) & (uint64_t)1;

    // Ustawia docelowy sygnał na znaleziony.
    dest[dest_id] |= (bit_value << dest_bit);
}

/** IMPLEMENTACJA LISTY **/

// Struktura węzła w liście.
typedef struct Node {
    moore_t *ma;            // Automat, do którego podpięte są sygnały.
    size_t signals_number;  // Ilośc sygnałów podpiętych do konkretnego Automatu.
    struct Node *next;
    // Wskaźnik na poprzedni element, dla łatwiejszego usuwania z listy.
    struct Node *prev;
} Node;
typedef Node *list;

// Tworzy węzęł w liście z informacją o ilości podłączonych sygnałów do "at".
list createNode(moore_t *at, size_t num) {
    list newNode = (list)malloc(sizeof(Node));

    // Błąd alokacji pamięci.
    if (newNode == NULL) {
        errno = ENOMEM;
        return NULL;
    }
    newNode->ma              = at;
    newNode->signals_number = num;
    newNode->next           = NULL;
    newNode->prev           = NULL;
    return newNode;
}

// Usuwa węzęł z listy.
void removeElem(list *head, list node) {
    if (head == NULL || *head == NULL || node == NULL) return;

    if (*head == node) {
        *head = node->next;
    }

    if (node->next != NULL) {  // Łączy następny węzęł z poprzednim.
        node->next->prev = node->prev;
    }

    if (node->prev != NULL) {  // Łączy poprzedni węzeł z następnym.
        node->prev->next = node->next;
    }

    free(node);  // Zwalnia pamieć.
}

// Dodawanie węzła do listy o ile węzła z automatem "u" jeszcze na niej nie ma.
list add_if_not_added(list *head, moore_t *u, size_t num) {
    list ptr = *head;
    while (ptr != NULL) {
        // Jeżeli węzęł z autmatem "u" już jest na liście to aktualizuje
        // liczbę podpiętych sygnałów.
        if (ptr->ma == u) {
            ptr->signals_number += num;
            return ptr;
        }
        ptr = ptr->next;
    }

    // Jeżeli wcześniej nie było podpiętych sygnałów do "u", to tworzy węzęł.
    list newNode = createNode(u, num);

    // Błąd allokacji pamięci.
    if (newNode == NULL) {
        errno = ENOMEM;
        return NULL;
    }

    // Dodaje nowy węzeł na początek listy.
    newNode->next = *head;
    if (*head != NULL) {
        (*head)->prev = newNode;
    }
    *head = newNode;

    return newNode;
}

/** IMPLEMENTACJA STRUKTURY AUTOMATU **/

// Struktura przechowywująca informacje o bitach wejściowych automatu.
// Indeks w tablicy reprezentuje numer sygnału.
typedef struct input_bits {
    moore_t *ma;        // Z jakiego automatu podpięty jest i-ty sygnał.
    list _output_ptr;   // Wskaźnik na listę z informacjami o podpięciach "ma".
    int id;             // Indeks sygnału w "ma".
} input_bits;

struct moore {
    size_t input_size;   // Liczba wejść.
    size_t state_size;   // Liczba wyjśc.
    size_t output_size;  // Liczba stanów.

    uint64_t *state;        // Aktualny stan.
    uint64_t *input;        // Aktualne wejście.
    uint64_t *output;       // Akutalne wyjście.
    uint64_t *temp_state;   // Pomocniczy stan obliczany przy ma_stepie.

    transition_function_t transition_function;  // Funkcja przejścia.
    output_function_t output_function;          // Funkcja wyjścia.

    list _output_list;         // Informacje o podłączeniach sygnałów wyjścia.
    input_bits *_input_array;  // Informacje o podłączeniach sygnałów wejścia.
};

// Oblicza ilość bloków złożonych z uint64_t dla podnej liczby bitów.
size_t sufit(size_t n) {
    return (n + BLOCK_SIZE - 1) / BLOCK_SIZE;
}

// Funkcja tworząca pełen automat.
moore_t *ma_create_full(size_t n, size_t m, size_t s, transition_function_t t,
                        output_function_t y, uint64_t const *q) {
    // Niepoprawne dane.
    if (m == 0 || s == 0 || t == NULL || y == NULL || q == NULL) {
        errno = EINVAL;
        return NULL;
    }
    moore_t *new_ma = malloc(sizeof(moore_t));

    // Błąd alokacji pamięci.
    if (new_ma == NULL) {
        errno = ENOMEM;
        return NULL;
    }

    // Ustawianie wartości, funkcji i alokowanie pamięci.
    new_ma->input_size          = n;
    new_ma->output_size         = m;
    new_ma->state_size          = s;
    new_ma->transition_function = t;
    new_ma->output_function     = y;

    // Liczba bloków w pojedynczej tablicy jest sufitem z odpowiendiej liczby
    // jeden blok to jeden uint64_t.
    new_ma->state           = calloc(sufit(s), sizeof(uint64_t));
    new_ma->temp_state      = calloc(sufit(s), sizeof(uint64_t));
    new_ma->output          = calloc(sufit(m), sizeof(uint64_t));
    new_ma->input           = calloc(sufit(n), sizeof(uint64_t));
    new_ma->_input_array    = malloc(n * sizeof(input_bits));
    new_ma->_output_list    = NULL;

    // Inicjalizuje tablicę z informacjami o sygnałach wejścia.
    if (new_ma->_input_array != NULL) {
        for (size_t i = 0; i < n; i++) {
            new_ma->_input_array[i].ma          = NULL;
            new_ma->_input_array[i].id          = 0;
            new_ma->_input_array[i]._output_ptr = NULL;
        }
    }

    // Błąd alokacji pamięci.
    if (new_ma->state == NULL || new_ma->output == NULL || new_ma->input == NULL ||
        new_ma->_input_array == NULL || new_ma->temp_state == NULL) {
        ma_delete(new_ma);  // Usuwa wcześniej zainicjalizowane elementy automatu.
        errno = ENOMEM;
        return NULL;
    }

    // Ustawia wartości początkowe stanu.
    for (size_t i = 0; i < sufit(s); i++) {
        new_ma->state[i] = q[i];
    }

    // Ustawia output dla stanu początkowego.
    new_ma->output_function(new_ma->output, new_ma->state, new_ma->output_size,
                            new_ma->state_size);
    return new_ma;
}

// Funkcja identycznościowa do ma_create_simple.
void identity_function(uint64_t *output, uint64_t const *state, size_t s, size_t) {
    for (size_t i = 0; i < sufit(s); i++) {
        output[i] = state[i];
    }
}

// Funkcja tworząca prosty automat.
moore_t *ma_create_simple(size_t n, size_t m, transition_function_t t) {
    if(m == 0 || t == NULL){
        errno = EINVAL;
        return NULL;
    }
    // Tablica pomocnicza. Reprezentuje stan początkowy automatu prostego.
    uint64_t *q = calloc(sufit(m), sizeof(uint64_t));

    // Bład alokacji pamięci.
    if (q == NULL) {
        errno = ENOMEM;
        return NULL;
    }
    moore_t *new_ma = ma_create_full(n, m, m, t, identity_function, q);
    free(q);

    // Błąd alokacji pamięci.
    if (new_ma == NULL) {
        errno = ENOMEM;
        return NULL;
    }
    return new_ma;
}

// Odłącza num sygnałów automatu a_in.
int ma_disconnect(moore_t *a_in, size_t in, size_t num) {
    // Niepoprawne dane.
    if (a_in == NULL || (uint64_t)in + num > a_in->input_size || num == 0 ) {
        errno = EINVAL;
        return FAIL;
    }
    for (size_t i = in; i < in + num; i++) {
        // Odłącza tylko te sygnały, które były podłączone.
        if (a_in->_input_array[i].ma != NULL) {
            moore_t *a_from = a_in->_input_array[i].ma;
            list from_ptr   = a_in->_input_array[i]._output_ptr;

            // Aktualizuje informacje o ilości podpiętych sygnałów w a_from.
            if (from_ptr != NULL) {
                if (from_ptr->signals_number == 1) {
                    removeElem(&(a_from->_output_list), from_ptr);
                } else {
                    from_ptr->signals_number--;
                }
            }

            // Zeruje informacje o połączeniach na a_in.
            a_in->_input_array[i].ma            = NULL;
            a_in->_input_array[i]._output_ptr   = NULL;
            a_in->_input_array[i].id            = 0;
        }
    }
    return PASS;
}

// Odłącza wszystkie sygnały podpięte od automatu "d" w automacie "a".
void ma_disconnect_all(moore_t *a, moore_t *d) {
    // Niepoprawne dane.
    if (a == NULL || d == NULL) {
        errno = EINVAL;
        return;
    }
    for (size_t i = 0; i < a->input_size; i++) {
        if (a->_input_array[i].ma == d) {
            ma_disconnect(a, i, 1);
        }
    }
}

// Usuwa automat "a".
void ma_delete(moore_t *a) {
    // Automat jest "NULLEM" - funkcja nic nie robi.
    if (a == NULL) {
        return;
    }

    // Odłącza sygnały z tablicy z wejściami, aby odpiąć "a", z list
    // na automatach których wyjście było podpięte do wejścia "a".
    for (size_t i = 0; i < a->input_size; i++) {
        if (a->_input_array != NULL) {
            if (a->_input_array[i].ma != NULL) {
                ma_disconnect(a, i, 1);
            }
        }
    }

    // Usuwa listę z informacjami o podłączeniach wyjścia i odpina podpięcia
    // wyjścia "a" z wszystkich automatów, gdzie takie podpięcie występuje/
    if (a->_output_list) {
        while (a->_output_list->next != NULL) {
            a->_output_list = a->_output_list->next;
            ma_disconnect_all(a->_output_list->prev->ma, a);
        }
        ma_disconnect_all(a->_output_list->ma, a);
    }

    // Usuwa całą zaallokowaną pamięć automatu.
    free(a->_input_array);
    free(a->input);
    free(a->state);
    free(a->output);
    free(a->temp_state);
    free(a);
}

// Łączy num sygnałów wyjściowych a_out (indeksy od out) do a_in (indeksy od in).
int ma_connect(moore_t *a_in, size_t in, moore_t *a_out, size_t out, size_t num) {
    // Niepoprawne dane.
    if (a_in == NULL || a_out == NULL || (uint64_t)in + num > (a_in->input_size) ||
        (uint64_t)out + num > (a_out->output_size) || num == 0) {
        errno = EINVAL;
        return FAIL;
    }

    // Dodaje informacje o podpiętych sygnałach wyjścia do a_out.
    list ptr = add_if_not_added(&(a_out->_output_list), a_in, num);

    // Błąd alokacji pamięci.
    if (ptr == NULL) {
        errno = ENOMEM;
        return FAIL;
    }

    // Odłącza sygnały [in, in + num] w a_in, ponieważ będą zmienione.
    ma_disconnect(a_in, in, num);

    // Podłącza sygnały [out, out + num] a_out do sygnałów [in, in + num] a_in.
    for (size_t i = 0; i < num; i++) {
        a_in->_input_array[i + in].ma           = a_out;
        a_in->_input_array[i + in].id           = out + i;
        a_in->_input_array[i + in]._output_ptr  = ptr;
    }
    return PASS;
}

// Ustawia wejście automatu.
int ma_set_input(moore_t *a, uint64_t const *input) {
    // Niepoprawne dane.
    if (a == NULL || input == NULL) {
        errno = EINVAL;
        return FAIL;
    }

    // Ustawia niepodłączone sygnały na te z podanego inputu.
    for (size_t i = 0; i < sufit(a->input_size); ++i) {
        a->input[i] = input[i];
    }
    return PASS;
}

// Ustawia stan automatu.
int ma_set_state(moore_t *a, uint64_t const *state) {
    // Niepoprawne dane
    if (a == NULL || state == NULL) {
        errno = EINVAL;
        return FAIL;
    }

    // Ustawia stan automatu.
    for (size_t i = 0; i < sufit(a->state_size); i++) {
        a->state[i] = state[i];
    }

    // Aktualizuje wyjście automatu dla nowego stanu.
    a->output_function(a->output, a->state, a->output_size, a->state_size);
    return 0;
}

// Przekazuje wskaźnik na wyjście automatu.
uint64_t const *ma_get_output(moore_t const *a) {
    // Niepoprawne dane.
    if (a == NULL) {
        errno = EINVAL;
        return NULL;
    }
    return a->output;
}

// Wykonuje krok obliczeń podanych num automatów.
int ma_step(moore_t *at[], size_t num) {
    // Niepoprawne dane.
    if (at == NULL || num == 0) {
        errno = EINVAL;
        return FAIL;
    }

    // Niepoprawne dane dla pojedynczego automatu.
    for(size_t i = 0; i < num; i++){
        if (at[i] == NULL) {
            errno = EINVAL;
            return FAIL;
        }
    }
    for (size_t i = 0; i < num; i++) {
        // Aktualizuje wejście dla pojedynczego automatu.
        for (size_t j = 0; j < at[i]->input_size; j++) {
            if (at[i]->_input_array[j].ma != NULL) {
                size_t l = at[i]->_input_array[j].id;
                moore_t *out = at[i]->_input_array[j].ma;
                podmien_bity(at[i]->input, j, out->output, l);
            }
        }
        // Aktualizuje stan pojedynczego automatu.
        
        at[i]->transition_function(at[i]->temp_state, at[i]->input, at[i]->state,
                                   at[i]->input_size, at[i]->state_size);
        for(size_t j = 0; j < sufit(at[i]->state_size); j++){
            at[i]->state[j] = at[i]->temp_state[j];
        }
    }

    // Aktualizuje wyjście dla pojedynczego automatu.
    for (size_t i = 0; i < num; i++) {
        at[i]->output_function(at[i]->output, at[i]->state, at[i]->output_size,
                               at[i]->state_size);
    }
    return PASS;
}
