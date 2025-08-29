/**
 * @file
 * @brief The intelhex component
 * @internal
 *
 * @copyright (C) 2023 Melexis N.V.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 * @endinternal
 *
 * @ingroup lib_intelhex
 *
 * @details This file contains the implementations of the intelhex component.
 */
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "esp_log.h"

#include "intelhex.h"

static const char *TAG = "ihex";

static uint8_t fill_pattern = 0x00u;

/** convert a line of intelhex into binary
 *
 * @param[in]  line  line to be decoded.
 * @param[in]  line_len  length of line to be decoded.
 * @param[out]  address  address as found in the line.
 * @param[out]  type  address as found in the line.
 * @param[out]  data  data as found in the line (needs to be deleted by caller).
 * @param[out]  data_len  length of the data.
 * @retval  true  parsing went fine.
 * @retval  false  otherwise.
 *
 * @note
 * example line content:
 *   :10582000F854DA76231B0001F854DA76231B0000C3
 */
static bool parseline(char * line,
                      size_t line_len,
                      uint32_t * address,
                      uint8_t * type,
                      uint8_t ** data,
                      uint8_t * data_len) {
    uint8_t sum = 0;
    uint8_t value;
    uint8_t character;
    bool first = true;
    uint8_t * payload = NULL;

    for (size_t i = 1; i < line_len; i++) {
        character = line[i];

        if ((character >= '0') && (character <= '9')) {
            character -= '0';
        } else if ((character >= 'A') && (character <= 'Z')) {
            character -= 'A' - 10;
        } else if ((character >= 'a') && (character <= 'z')) {
            character -= 'a' - 10;
        } else {
            /* invalid char */
            free(payload);
            return false;
        }

        if (first) {
            value = character << 4;
        } else {
            value |= character;
            sum += value;

            switch ((i - 1) / 2) {
                case 0:
                    /* byte count */
                    if (value != ((line_len - 1) / 2) - 5) {
                        /* byte count seems not to fit with line length */
                        return false;
                    }
                    *data_len = value;
                    if (*data_len > 0) {
                        payload = (uint8_t*)malloc((size_t)*data_len);
                        if (payload == NULL) {
                            ESP_LOGE(TAG, "failed allocating memory (%d)", *data_len);
                            return false;
                        }
                    }
                    break;

                case 1:
                    /* first address byte */
                    *address = value << 8;
                    break;

                case 2:
                    /* second address byte */
                    *address |= value;
                    break;

                case 3:
                    /* type */
                    *type = value;
                    break;

                default:
                    /* data and checksum */
                    int data_pos = ((i - 1) / 2) - 4;
                    if (data_pos < *data_len) {
                        payload[data_pos] = value;
                    }
                    break;
            }
        }

        first = !first;
    }

    *data = payload;
    return sum == 0;
}

bool intelhex_readLine(char * line, uint32_t * extended_address, ihexContainer_t ** container) {
    bool retval = false;
    if ((line[0] == ':') && (strlen(line) >= 11) && ((strlen(line) % 2) != 0)) {
        /* invalid length lines are ignored */
        uint32_t address;
        uint8_t type;
        uint8_t * data = NULL;
        uint8_t data_len;

        retval = parseline(line, strlen(line), &address, &type, &data, &data_len);
        if (retval != true) {
            /* Ignore non parsable lines (incorrect checksum, invalid chars, ...) */
            free(data);
            data = NULL;
        }

        if (data != NULL) {
            bool pl_used = false;
            switch(type) {
                case 0:
                    /* Data */
                    address += *extended_address;
                    ihexContainer_t * line_container = malloc(sizeof(ihexContainer_t));
                    if (line_container != NULL) {
                        line_container->start_address = address;
                        line_container->end_address = address + data_len - 1;
                        line_container->data = data;
                        line_container->next = NULL;
                        *container = line_container;
                        pl_used = true;
                    }
                    break;

                case 1:
                    /* End Of File */
                    break;

                case 2:
                    /* Extended Segment Address */
                    if (data_len == 2) {
                        *extended_address = ((uint32_t)data[0] << 8) | (uint32_t)data[1];
                        *extended_address <<= 4;
                    }
                    break;

                case 3:
                    /* Start Segment Address - ignored */
                    break;

                case 4:
                    /* Extended Linear Address */
                    if (data_len == 2) {
                        *extended_address = ((uint32_t)data[0] << 8) | (uint32_t)data[1];
                        *extended_address <<= 16;
                    }
                    break;

                case 5:
                    /* Start Linear Address - ignored */
                    break;
            }

            if (!pl_used) {
                free(data);
            }
        }
    }

    return retval;
}

void intelhex_setFillPattern(uint8_t fill) {
    fill_pattern = fill;
}

ihexContainer_t * intelhex_read(char * file_content, size_t buff_len) {
    uint32_t extended_address = 0;
    ihexContainer_t * first_container = NULL;
    ihexContainer_t * prev_container = NULL;

    char * line_start = strtok(file_content, "\r\n");

    while (line_start != NULL) {
        ihexContainer_t * container = NULL;
        if (intelhex_readLine(line_start, &extended_address, &container) == true) {
            if (container != NULL) {
                container->prev = prev_container;
                if (prev_container != NULL) {
                    prev_container->next = container;
                } else {
                    first_container = container;
                }
                prev_container = container;
            }
        }
        line_start = strtok(NULL, "\r\n");
    }

    return first_container;
}

void intelhex_free(ihexContainer_t * container) {
    ihexContainer_t * next = container;
    while (next != NULL) {
        ihexContainer_t * tofree = next;
        next = tofree->next;
        free(tofree->data);
        free(tofree);
    }
}

uint32_t intelhex_minAddress(ihexContainer_t * container) {
    uint32_t address = 0xFFFFFFFFu;
    ihexContainer_t * next = container;
    while (next != NULL) {
        if (next->start_address < address) {
            address = next->start_address;
        }
        next = next->next;
    }
    return address;
}

uint32_t intelhex_maxAddress(ihexContainer_t * container) {
    uint32_t address = 0u;
    ihexContainer_t * next = container;
    while (next != NULL) {
        if (next->end_address > address) {
            address = next->end_address;
        }
        next = next->next;
    }
    return address;
}

size_t intelhex_countBytesInRange(ihexContainer_t * container, uint32_t address, size_t length) {
    size_t pos = 0;
    size_t count = 0;
    ihexContainer_t * next = container;
    while ((next != NULL) && (pos < length)) {
        if ((next->start_address <= (address + pos)) && (next->end_address >= (address + pos))) {
            size_t cpy_len = length - pos;
            if (cpy_len > (next->end_address - (address + pos) + 1)) {
                cpy_len = next->end_address - (address + pos) + 1;
            }
            count += cpy_len;
            pos += cpy_len;
        } else if (next->end_address >= (address + pos)) {
            /* seems there is a gap as some relevant data is in here */
            size_t set_len = next->start_address - (address + pos);
            if ((pos + set_len) > length) {
                set_len = length - pos;
            }
            pos += set_len;
            size_t cpy_len = length - pos;
            if (cpy_len > (next->end_address - (address + pos) + 1)) {
                cpy_len = next->end_address - (address + pos) + 1;
            }
            count += cpy_len;
            pos += cpy_len;
        }
        next = next->next;
    }
    return count;
}

size_t intelhex_get(ihexContainer_t * container, uint32_t address, uint8_t * data, size_t length) {
    size_t retval = 0;
    ihexContainer_t * next = container;
    while ((next != NULL) && (retval < length)) {
        if ((next->start_address <= (address + retval)) && (next->end_address >= (address + retval))) {
            size_t cpy_len = length - retval;
            if (cpy_len > (next->end_address - (address + retval) + 1)) {
                cpy_len = next->end_address - (address + retval) + 1;
            }
            memcpy(&data[retval], &next->data[address + retval - next->start_address], cpy_len);
            retval += cpy_len;
        }
        next = next->next;
    }
    return retval;
}

size_t intelhex_getFilled(ihexContainer_t * container, uint32_t address, uint8_t * data, size_t length) {
    size_t retval = 0;
    ihexContainer_t * next = container;
    while ((next != NULL) && (retval < length)) {
        if ((next->start_address <= (address + retval)) && (next->end_address >= (address + retval))) {
            size_t cpy_len = length - retval;
            if (cpy_len > (next->end_address - (address + retval) + 1)) {
                cpy_len = next->end_address - (address + retval) + 1;
            }
            memcpy(&data[retval], &next->data[address + retval - next->start_address], cpy_len);
            retval += cpy_len;
        } else if (next->end_address >= (address + retval)) {
            /* seems there is a gap as some relevant data is in here */
            size_t set_len = next->start_address - (address + retval);
            if ((retval + set_len) > length) {
                set_len = length - retval;
            }
            memset(&data[retval], fill_pattern, set_len);
            retval += set_len;
            size_t cpy_len = length - retval;
            if (cpy_len > (next->end_address - (address + retval) + 1)) {
                cpy_len = next->end_address - (address + retval) + 1;
            }
            memcpy(&data[retval], &next->data[address + retval - next->start_address], cpy_len);
            retval += cpy_len;
        }
        next = next->next;
    }
    if (retval < length) {
        /* fill remainder */
        size_t set_len = length - retval;
        memset(&data[retval], fill_pattern, set_len);
        retval += set_len;
    }
    return retval;
}

