/* Copyright 2026 N7SIX
 * https://github.com/n7six
 *
 * Licensed under the Apache License, Version 2.0 (the  License);
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an AS IS BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 * ApeX-only MDC roger variants (MENU > Roger: MDC-EP / MDC-2P / MDC-EL).
 * Self-contained module: all new ApeX roger code lives here (and in
 * driver/mdc.c) so the upstream driver files driver/bk4829.c and
 * driver/bk4819.h keep their original copyrights pristine — they only
 * carry a minimal dispatch hook each.
 *
 * Gated by N7SIX_APEX (ApeX edition only).
 */

#ifndef DRIVER_MDC_H
#define DRIVER_MDC_H

#include <stddef.h>
#include "driver/bk4819.h"

#ifdef N7SIX_APEX

// Dispatcher called from BK4819_PlayRoger() (see the hook in driver/bk4829.c).
// Sole public entry: the three variant bodies are static inside driver/mdc.c.
void MDC_PlayApexRoger(BK4819_FilterBandwidth_t Bandwidth);

/* ------------------------------------------------------------
 * K1 Series MDC-1200 Post-Id support (software FFSK)
 * ----------------------------------------------------------- */

/** @brief Send MDC-1200 Post-Id burst (K1 Series style software FFSK)
 * @details Sends a Post-Id MDC-1200 burst using software FFSK via the
 *          BK4819 Tone-1 generator, matching the Gen8.5 approach.
 *          The burst uses the user's MDC1200_ID from EEPROM.
 * @param preamble_cycles Number of preamble cycles (33 space + 20 mark repetitions)
 */
void MDC1200_SendPostID(uint8_t preamble_cycles);

/* ------------------------------------------------------------
 * MDC-1200 Encode/Decode Support
 * ----------------------------------------------------------- */

/** @brief Encode a single MDC-1200 packet
 * @param[out] data Buffer to receive the encoded packet (minimum 42 bytes)
 * @param op MDC1200 operation code
 * @param arg MDC1200 argument
 * @param unit_id MDC1200 unit ID (12-bit value, 0-4095)
 * @return Number of bytes encoded (up to 42)
 */
unsigned int MDC1200_encode_single_packet(void *data, const uint8_t op, const uint8_t arg, const uint16_t unit_id);

/** @brief Reset MDC-1200 receive state */
void MDC1200_reset_rx(void);

/** @brief Process MDC-1200 received data
 * @param[out] op MDC1200 operation code
 * @param[out] arg MDC1200 argument
 * @param[out] unit_id MDC1200 unit ID
 * @return true if valid MDC-1200 data was processed */
bool MDC1200_process_rx_data(const uint8_t *data, size_t data_len,
                              uint8_t *op, uint8_t *arg, uint16_t *unit_id);

/* ------------------------------------------------------------
 * MDC-1200 Roger Variants (ApeX-only)
 * ----------------------------------------------------------- */

/* -----------------------------------------------------------
 * MDC-1200 Constants and Types
 * ----------------------------------------------------------- */

/** MDC-1200 operation codes */
typedef enum {
    MDC1200_OP_CODE_PTT_ID         = 0x01,   /**< Push-to-talk ID */
    MDC1200_OP_CODE_POST_ID        = 0x01,   /**< Post-identification */
    MDC1200_OP_CODE_REMOTE_MONITOR = 0x11,  /**< Remote monitor */
    MDC1200_OP_CODE_STATUS_REQ     = 0x22,  /**< Status request */
    MDC1200_OP_CODE_RADIO_ENABLE   = 0x2B,  /**< Radio enable */
    MDC1200_OP_CODE_RADIO_DISABLE  = 0x2B,  /**< Radio disable */
    MDC1200_OP_CODE_CALL_ALERT     = 0x35,  /**< Call alert */
    MDC1200_OP_CODE_STS_XX         = 0x46,  /**< Selective tonal signal */
    MDC1200_OP_CODE_MSG_XX         = 0x47,  /**< Message */
    MDC1200_OP_CODE_RADIO_CHECK    = 0x63   /**< Radio check */
} mdc1200_op_code_t;

/** MDC-1200 sync word (5 bytes, MSB first) */
extern const uint8_t mdc1200_sync[5];

/** MDC-1200 sync word with CRC XOR'd */
extern uint8_t mdc1200_sync_suc_xor[sizeof(mdc1200_sync)];

/** Current MDC-1200 operation code (set during receive processing) */
extern uint8_t mdc1200_op;

/** Current MDC-1200 argument (set during receive processing) */
extern uint8_t mdc1200_arg;

/** Current MDC-1200 unit ID (set during receive processing) */
extern uint16_t mdc1200_unit_id;

/** MDC-1200 rx ready timeout (in 500ms ticks) */
extern uint8_t mdc1200_rx_ready_tick_500me;

/* @brief MDC-1200 FEC constraint length */
#define MDC1200_FEC_K          7u

/* @brief MDC-1200 sync word length */
#define MDC1200_SYNC_LEN       5u

/* @brief MDC-1200 maximum packet size */
#define MDC1200_PACKET_CAP     42u

/* @brief MDC-1200 FSK TX gain setting */
#define MDC1200_FSK_TX_GAIN    96u

/* @brief MDC-1200 TX bit timing (SysTick ticks at 48MHz) */
#define MDC_TX_BIT_TICKS       39870u



/* TrueMDC Gen8.5 software FFSK transmitter.
 * The BK4829's Tone-1 generator (REG_70/REG_71) is the modem.
 * Each 1200-baud symbol is timed from SysTick while the tone generator
 * switches between 1200 Hz (mark/1) and 1800 Hz (space/0). */
void MDC1200_SendPostID(uint8_t preamble_cycles);

#endif /* N7SIX_APEX */

#endif /* DRIVER_MDC_H */



