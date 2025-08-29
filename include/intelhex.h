/**
 * @file
 * @brief The intelhex component definitions.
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
 * @details This file contains the definitions of the intelhex component.
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ihexContainer_s {
    uint32_t start_address;
    uint32_t end_address;
    uint8_t * data;
    void * prev;
    void * next;
} ihexContainer_t;

/** interpret a single intelhex file line
 *
 * @param[in]  line  pointer to the line to read.
 * @param[in|out]  extended_address  current extended address value.
 * @param[out] container  pointer to the intel hex container for this line.
 * @retval  true  decoding of the line went fine.
 * @retval  false  otherwise.
 */
bool intelhex_readLine(char * line, uint32_t * extended_address, ihexContainer_t ** container);

/** configure the fill pattern used by intelhex_getFilled()
 *
 * @param[in]  fill  pattern to be used while filling.
 */
void intelhex_setFillPattern(uint8_t fill);

/** read and parse a intelhex file
 *
 * @param[in]  file_content  buffer with the intelhex file content.
 * @param[in]  buff_len  length of the buffer.
 * @returns  object of the intelhex file content (NULL if something failed).
 */
ihexContainer_t * intelhex_read(char * file_content, size_t buff_len);

/** free objects as created by intelhex_read()
 *
 * @param[in]  container  object to be freed.
 */
void intelhex_free(ihexContainer_t * container);

/** get the minimum address as available in the intelhex file
 *
 * @param[in]  container  object as returned by intelhex_read().
 * @returns  minimum address found in intelhex file (0xFFFFFFFF if no content).
 */
uint32_t intelhex_minAddress(ihexContainer_t * container);

/** get the maximum address as available in the intelhex file
 *
 * @param[in]  container  object as returned by intelhex_read().
 * @returns  maximum address found in intelhex file (0 if no content).
 */
uint32_t intelhex_maxAddress(ihexContainer_t * container);

/** count the number of bytes defined in the intelhex file in a range
 *
 * @param[in]  container  intelhex container returned by intelhex_read().
 * @param[in]  address  address to start counting from.
 * @param[in]  length  length of the range to be searched.
 * @returns  number of defined bytes found in the given range.
 */
size_t intelhex_countBytesInRange(ihexContainer_t * container, uint32_t address, size_t length);

/** get a section from the intelhex file
 *
 * @param[in]  container  intelhex container returned by intelhex_read().
 * @param[in]  address  address to start reading from.
 * @param[out]  data  buffer to read to (shall be at least of size length).
 * @param[in]  length  length of the data to read.
 * @returns  length of the section been read (since function stops reading at the first gap found).
 */
size_t intelhex_get(ihexContainer_t * container, uint32_t address, uint8_t * data, size_t length);

/** get a section from the intelhex file with the gaps filled
 *
 * @param[in]  container  intelhex container returned by intelhex_read().
 * @param[in]  address  address to start reading from.
 * @param[out]  data  buffer to read to (shall be at least of size length).
 * @param[in]  length  length of the data to read.
 * @returns  length of the section been read.
 */
size_t intelhex_getFilled(ihexContainer_t * container, uint32_t address, uint8_t * data, size_t length);

#ifdef __cplusplus
}
#endif
