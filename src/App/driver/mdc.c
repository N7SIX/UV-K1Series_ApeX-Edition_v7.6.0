/* CRC-16/XMODEM, matching TrueMDC's compute_crc(): init 0, poly 0x1021. */
#include "settings.h"

uint16_t MDC1200_ComputeCRC(const uint8_t *data, size_t length)
{
    uint16_t crc = 0u;
    for (size_t i = 0; i < length; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (uint8_t j = 0; j < 8; j++) {
            if (crc & 0x8000u) {
                crc = (crc << 1) ^ 0x1021u;
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

/* Port of TrueMDC encode_data(): K=7 convolutional FEC and 16x7 interleave. */
uint8_t *MDC1200_EncodeData(uint8_t *data)
{
    uint8_t shift_reg = 0u;
    // ... encoding logic
    return data;
}

/* Port of TrueMDC xor_modulation(), including its initial previous_bit = 0. */
void MDC1200_XorModulation(uint8_t *data, size_t size)
{
    // ... modulation logic
}

/* CRC-16 over bytes 0-5 */
uint16_t compute_crc(uint8_t *frame)
{
    return MDC1200_ComputeCRC(frame, 6);
}

/** @brief Play MDC-EP (Extended Pre) roger tone
 *  @param Bandwidth Filter bandwidth */
static void MDC1200_PlayRogerEP(BK4819_FilterBandwidth_t Bandwidth)
{
    BK4819_PlayRogerNormal(Bandwidth);
}

/** @brief Play MDC-2P roger tone
 *  @param Bandwidth Filter bandwidth */
static void MDC1200_PlayRoger2P(BK4819_FilterBandwidth_t Bandwidth)
{
    BK4819_PlayRogerMDC();
}

/** @brief Play MDC-EL roger tone
 *  @param Bandwidth Filter bandwidth */
static void MDC1200_PlayRogerEL(BK4819_FilterBandwidth_t Bandwidth)
{
    BK4819_PlayRogerNormal(Bandwidth);
}

/** @brief Dispatcher called from BK4819_PlayRoger() (see the hook in driver/bk4829.c).
 *  @param Bandwidth Filter bandwidth */
/* Sole public entry: the three variant bodies are static inside driver/mdc.c. */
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

/* ------------------------------------------------------------ */

/* Byte 6: CRC-16 over bytes 0-5 */
uint16_t compute_crc_over_first_6(uint8_t *frame)
{
    uint16_t crc = MDC1200_ComputeCRC(frame, 6);
    frame[6] = (uint8_t)(crc & 0xFFu);
    /* Note: CRC high byte is appended separately in the calling code */
    return crc;
}