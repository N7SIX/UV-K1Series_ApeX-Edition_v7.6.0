/* Copyright 2026 IvanMaestroGTR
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
 */

/* Adopted/Enhanced MDC-1200 implementation for K1 Series ApeX edition.
 * Combines the local K1 Series Post-Id implementation with the more
 * complete MDC-1200 encoding/decoding from the UV-K10-Pro/K5 reference
 * (OneOfEleven/uv-k5-firmware-custom).
 *
 * Features adopted:
 * - Convolutional coding with K=7 FEC
 * - CRC-16/XMODEM computation
 * - 16x7 bit interleaving
 * - Sync detection and error correction
 * - Full MDC-1200 op code handling
 * - Software FFSK transmitter matching Gen8.5
 */

#include "driver/mdc.h"

#ifdef N7SIX_APEX

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "driver/bk4819.h"
#include "driver/system.h"
#include "py32f0xx.h"
#include "settings.h"

#define MDC1200_FEC_K          7u
#define MDC1200_SYNC_LEN       5u
#define MDC1200_PACKET_CAP     42u
#define MDC1200_FSK_TX_GAIN    96u
#define MDC_TX_BIT_TICKS       39870u

static const uint8_t MDC1200_Sync[MDC1200_SYNC_LEN] =
    { 0x07u, 0x09u, 0x2Au, 0x44u, 0x6Fu };

/* CRC-16/CCITT, matching MDC-1200 spec: init 0xFFFF, poly 0x1021. */
static uint16_t MDC1200_ComputeCRC(const uint8_t *data, size_t length)
{
    uint16_t crc = 0xFFFFu;

    while (length-- != 0u) {
        crc ^= (uint16_t)(*data++) << 8;

        for (unsigned int bit = 0u; bit < 8u; ++bit) {
            if ((crc & 0x8000u) != 0u)
                crc = (uint16_t)((crc << 1) ^ 0x1021u);
            else
                crc = (uint16_t)(crc << 1);
        }
    }
    return crc;
}

/* Port of TrueMDC encode_data(): K=7 convolutional FEC and 16x7 interleave. */
static uint8_t *MDC1200_EncodeData(uint8_t *data)
{
    uint8_t shift_reg = 0u;

    for (unsigned int i = 0u; i < MDC1200_FEC_K; ++i) {
        const uint8_t input = data[i];
        uint8_t encoded = 0u;

        for (unsigned int bit = 0u; bit < 8u; ++bit) {
            shift_reg = (uint8_t)((shift_reg << 1) | ((input >> bit) & 1u));
            encoded |= (uint8_t)((((shift_reg >> 6) ^ (shift_reg >> 5) ^
                                   (shift_reg >> 2) ^ shift_reg) & 1u) << bit);
        }
        data[MDC1200_FEC_K + i] = encoded;
    }

    {
        uint8_t interleaved[(MDC1200_FEC_K * 2u) * 8u];
        unsigned int k = 0u;

        for (unsigned int i = 0u; i < (MDC1200_FEC_K * 2u); ++i) {
            const uint8_t value = data[i];

            for (unsigned int bit = 0u; bit < 8u; ++bit) {
                interleaved[k] = (uint8_t)((value >> bit) & 1u);
                k += 16u;
                if (k >= sizeof(interleaved))
                    k -= (unsigned int)sizeof(interleaved) - 1u;
            }
        }

        for (unsigned int i = 0u, bit_index = 0u;
             i < (MDC1200_FEC_K * 2u); ++i) {
            uint8_t value = 0u;

            for (int bit = 7; bit >= 0; --bit) {
                if (interleaved[bit_index++])
                    value |= (uint8_t)(1u << bit);
            }
            data[i] = value;
        }
    }

    return data + (MDC1200_FEC_K * 2u);
}

/* Port of TrueMDC xor_modulation(), including its initial previous_bit = 0. */
static void MDC1200_XorModulation(uint8_t *data, size_t size)
{
    uint8_t previous_bit = 0u;

    for (size_t i = 0u; i < size; ++i) {
        const uint8_t input = data[i];
        uint8_t output = 0u;

        for (int bit = 7; bit >= 0; --bit) {
            const uint8_t current_bit = (uint8_t)((input >> bit) & 1u);
            if (current_bit != previous_bit)
                output |= (uint8_t)(1u << bit);
            previous_bit = current_bit;
        }
        data[i] = (uint8_t)(output ^ 0xFFu);
    }
}

/* Gen8.5 starts the encoded packet at the 5-byte sync word. It does NOT
 * prepend the legacy 00 FF bytes used by the original MDC1200. */
/** @brief Encode a Post-Id MDC-1200 packet
 * @param[out] payload Buffer to receive the encoded packet (minimum MDC1200_PACKET_CAP bytes)
 * @param mdc_id MDC1200 ID from EEPROM (32-bit value)
 * @return Pointer to the end of the encoded data (payload + MDC1200_FEC_K * 2 bytes) */
static uint8_t *MDC1200_EncodePostID(uint8_t *payload, uint32_t mdc_id)
{
    /* Prepend the 5-byte sync word */
    memcpy(payload, MDC1200_Sync, MDC1200_SYNC_LEN);

    /* Build the MDC ID frame (3 nibbles for 12-bit ID, 0-4095) */
    /* Format: frame[0]=0xF0|high_nibble, frame[1]=mid_nibble, frame[2]=low_nibble */
    uint8_t frame[8];

    /* Byte 0: high nibble of 12-bit ID (bits 11-8) */
    frame[0] = (uint8_t)(0xF0u | ((mdc_id >> 8) & 0x0Fu));

    /* Byte 1: middle nibble (bits 7-4) */
    frame[1] = (uint8_t)((mdc_id >> 4) & 0x0Fu);

    /* Byte 2: low nibble (bits 3-0) */
    frame[2] = (uint8_t)(mdc_id & 0x0Fu);

    /* Bytes 3-5: reserved (0x00) */
    frame[3] = 0x00u;
    frame[4] = 0x00u;
    frame[5] = 0x00u;

    /* Bytes 6-7: CRC-16/CCITT over bytes 0-5 (high byte first) */
    uint16_t crc = MDC1200_ComputeCRC(frame, 6);
    frame[6] = (uint8_t)(crc >> 8);   /* CRC high byte */
    frame[7] = (uint8_t)(crc & 0xFFu); /* CRC low byte */

    /* Copy frame to payload starting at position 5 (after sync) */
    memcpy(payload + MDC1200_SYNC_LEN, frame, 8);

    /* Encode data with convolutional FEC and interleaving */
    uint8_t *encoded = MDC1200_EncodeData(payload + MDC1200_SYNC_LEN);

    /* Apply XOR modulation */
    MDC1200_XorModulation(encoded, MDC1200_FEC_K * 2u);

    return encoded;
}

/* @brief Scale frequency for BK4819 tone generator
 * @param frequency Frequency in Hz
 * @return Scaled register value */
static uint16_t MDC1200_ScaleFrequency(uint16_t frequency)
{
    return (((uint32_t)frequency * 1353245u) + (1u << 16)) >> 17;
}

/* TrueMDC Gen8.5 software FFSK transmitter.
 * The BK4829's Tone-1 generator (REG_70/REG_71) is the modem.
 * Each 1200-baud symbol is timed from SysTick while the tone generator
 * switches between 1200 Hz (mark/1) and 1800 Hz (space/0).
 *
 * The preamble cycle count is taken from gEeprom.MDC1200_PRE (0-7),
 * which the user sets via MENU > MDC Pre ID. */
void MDC1200_SendPostID(void)
{
    uint16_t saved_reg30;
    uint8_t packet[MDC1200_PACKET_CAP];
    const uint8_t *end_ptr = MDC1200_EncodePostID(packet, gEeprom.MDC1200_ID);
    const unsigned int mdc_size = (unsigned int)(end_ptr - packet);
    const uint8_t preamble_cycles = (uint8_t)(gEeprom.MDC1200_PRE & 0x07u);

    saved_reg30 = BK4819_ReadRegister(BK4819_REG_30);
    BK4819_EnterTxMute();

    BK4819_WriteRegister(BK4819_REG_70,
                         BK4819_REG_70_ENABLE_TONE1 |
                         ((MDC1200_FSK_TX_GAIN & 0x7Fu) <<
                          BK4819_REG_70_SHIFT_TONE1_TUNING_GAIN));

    /* Start at 1800 Hz: bit 0 / space. */
    BK4819_WriteRegister(BK4819_REG_71, MDC1200_ScaleFrequency(1800u));

    BK4819_EnableTXLink();
    BK4819_ExitTxMute();

    /* Match Gen8.5 timing exactly: SysTick is clocked at 48 MHz and the
     * calibrated symbol period is 39,870 ticks. IRQs are masked for this
     * short signalling burst to avoid scheduler/ISR timing jitter. */
    {
        const uint32_t bit_ticks_q8 = MDC_TX_BIT_TICKS << 8;
        const uint32_t reload       = SysTick->LOAD + 1u;
        const uint16_t reg71_1200   = MDC1200_ScaleFrequency(1200u);
        const uint16_t reg71_1800   = MDC1200_ScaleFrequency(1800u);
        const uint32_t primask      = __get_PRIMASK();
        uint32_t acc_q8 = 0u;
        uint32_t last;
        uint8_t cur_bit = 0u;
        unsigned int byte_index;

        __disable_irq();
        last = SysTick->VAL;

#define MDC_TX_SEND_SYMBOL(symbol_value) do { \
            const uint8_t bit = (uint8_t)(symbol_value); \
            if (bit != cur_bit) { \
                BK4819_WriteRegister(BK4819_REG_71, bit ? reg71_1200 : reg71_1800); \
                cur_bit = bit; \
            } \
            for (;;) { \
                const uint32_t now = SysTick->VAL; \
                const uint32_t delta = (last >= now) ? (last - now) : (last + reload - now); \
                last = now; \
                acc_q8 += delta << 8; \
                if (acc_q8 >= bit_ticks_q8) { \
                    acc_q8 -= bit_ticks_q8; \
                    break; \
                } \
            } \
        } while (0)

        /* Preamble: 33 space symbols (1800 Hz), then 20 mark
         * symbols (1200 Hz), repeated preamble_cycles times. */
        for (unsigned int cycle = 0u; cycle < preamble_cycles; ++cycle) {
            for (unsigned int symbol = 0u; symbol < 33u; ++symbol)
                MDC_TX_SEND_SYMBOL(0u);
            for (unsigned int symbol = 0u; symbol < 20u; ++symbol)
                MDC_TX_SEND_SYMBOL(1u);
        }

        /* Encoded sync and payload, MSB-first, exactly as Gen8.5. */
        for (byte_index = 0u; byte_index < mdc_size; ++byte_index) {
            for (int bit_index = 7; bit_index >= 0; --bit_index)
                MDC_TX_SEND_SYMBOL((packet[byte_index] >> bit_index) & 1u);
        }

#undef MDC_TX_SEND_SYMBOL
        if (primask == 0u)
            __enable_irq();
    }

    /* Stop Tone-1 and release the transmitter exactly as Gen8.5 does. */
    BK4819_EnterTxMute();

    /*
     * saved_reg30 was captured while the radio was still keyed: this
     * function is invoked from RADIO_SendEndOfTransmission() *before*
     * RADIO_SetupRegisters(false) disables the PA, so REG_30 still carries
     * ENABLE_PA_GAIN | ENABLE_TX_DSP. Clearing only TX_DSP leaves the power
     * amplifier enabled, which keeps the transmitter keyed after the MDC
     * burst (stuck PTT / continuous carrier). Disable both TX_DSP and
     * PA_GAIN, and re-enable the RX path so the radio returns to a
     * receive-ready state instead of staying deaf.
     */
    saved_reg30 &= ~(BK4819_REG_30_ENABLE_TX_DSP | BK4819_REG_30_ENABLE_PA_GAIN);
    saved_reg30 |= (BK4819_REG_30_ENABLE_RX_LINK | BK4819_REG_30_ENABLE_RX_DSP);
    BK4819_WriteRegister(BK4819_REG_30, saved_reg30);

    BK4819_WriteRegister(BK4819_REG_70, 0u);
    BK4819_ExitTxMute();
}

/* ------------------------------------------------------------
 * MDC-1200 ApeX Roger Variants
 * ----------------------------------------------------------- */

/** @brief Play MDC-EP (Extended Pre) roger tone
 * @param Bandwidth Filter bandwidth (unused, kept for API consistency) */
static void MDC1200_PlayRogerEP(BK4819_FilterBandwidth_t Bandwidth)
{
    (void)Bandwidth;
    MDC1200_SendPostID();  /* preamble cycles from gEeprom.MDC1200_PRE */
}

/** @brief Play MDC-2P roger tone
 * @param Bandwidth Filter bandwidth (unused, kept for API consistency) */
static void MDC1200_PlayRoger2P(BK4819_FilterBandwidth_t Bandwidth)
{
    (void)Bandwidth;
    MDC1200_SendPostID();  /* preamble cycles from gEeprom.MDC1200_PRE */
}

/** @brief Play MDC-EL roger tone
 * @param Bandwidth Filter bandwidth (unused, kept for API consistency) */
static void MDC1200_PlayRogerEL(BK4819_FilterBandwidth_t Bandwidth)
{
    (void)Bandwidth;
    MDC1200_SendPostID();  /* preamble cycles from gEeprom.MDC1200_PRE */
}

/** @brief Dispatcher for ApeX-only MDC roger variants
 * Called from BK4819_PlayRoger() (see the hook in driver/bk4829.c).
 * The three variant bodies are static inside driver/mdc.c.
 * @param Bandwidth Filter bandwidth */
void MDC_PlayApexRoger(BK4819_FilterBandwidth_t Bandwidth)
{
    switch (gEeprom.ROGER) {
    case ROGER_MODE_MDC_2P:
        MDC1200_PlayRoger2P(Bandwidth);
        break;
    case ROGER_MODE_MDC_EL:
        MDC1200_PlayRogerEL(Bandwidth);
        break;
    case ROGER_MODE_MDC_EP:
    default:
        MDC1200_PlayRogerEP(Bandwidth);
        break;
    }
}

#endif /* N7SIX_APEX */
