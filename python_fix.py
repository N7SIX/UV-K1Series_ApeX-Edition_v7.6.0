import sys

# Read the file
with open('D:/N7SIX/Software/Quansheng/UV-K1Series_ApeX-Edition_v7.6.0/App/driver/mdc.c', 'r') as f:
    content = f.read()

# The new function to insert
new_function = '''

/* Post-Id encoder: 4 data bytes -> CRC-16 -> K=7 convolutional ECC
 * -> 16x7 bit interleave. Same approach as K10 Pro Gen8.5. */
static uint8_t *mdc1200_encode_post_id(uint8_t *data, uint16_t mdc_id)
{
    uint8_t packet[14];

    /* Build the 4-byte payload: opcode(0x01) + arg(0x00) + unit_id */
    packet[0] = 0x01;   /* PTT ID opcode */
    packet[1] = 0x00;   /* arg */
    packet[2] = (uint8_t)((mdc_id >> 8) & 0xFF);  /* high byte of MDC1200_ID */
    packet[3] = (uint8_t)(mdc_id & 0xFF);         /* low byte of MDC1200_ID */

    /* Append CRC-16 */
    uint16_t crc = mdc_crc16(packet, 4u);
    packet[4] = (uint8_t)(crc & 0x00FFu);
    packet[5] = (uint8_t)((crc >> 8) & 0x00FFu);
    packet[6] = 0;      /* padding */

    /* K=7 convolutional encoding and 16x7 bit interleave */
    mdc_encode_str(packet);

    /* Return pointer to end of encoded data */
    return packet + 7u;
}
'''

# Find the position after "return crc;" in the CRC function
# We look for the pattern and insert after it
target = "    return crc;\\n}"
pos = content.find(target)
if pos != -1:
    # Insert after the target
    new_content = content[:pos+len(target)] + new_function + content[pos+len(target):]
    with open('D:/N7SIX/Software/Quansheng/UV-K1Series_ApeX-Edition_v7.6.0/App/driver/mdc.c', 'w') as f:
        f.write(new_content)
    print("Success: Function inserted")
else:
    print("Error: Target not found")
    print(f"Looking for: {repr(target)}")
    print(f"Actual content around 350-360:")
    lines = content.split('\\n')
    for i, line in enumerate(lines[349:360], start=350):
        print(f"{i}: {repr(line)}")
