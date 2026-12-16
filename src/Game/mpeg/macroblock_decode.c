/* libmpeg.a's mpc.o: a macroblock's header, decoded by the IPU's VDEC */
#include <libmpeg.h>

typedef struct MpegMacroblockState
{
    char decoder[0x12C];
    int macroblockError;
    char unknown130[0x6F8];
    int refreshBits;
    unsigned int ipuCommand;
    char unknown830[0x18];
    unsigned int bits;
    int bitCount;
    char unknown850[0x8];
    int mpeg2;
} MpegMacroblockState;

void _waitIpuIdle(MpegMacroblockState *state);
long _sceMpegWaitIpuIdle64(MpegMacroblockState *state);
unsigned int _sceMpegPeepBit(MpegMacroblockState *state, int count);
void flushMacroblockBits(MpegMacroblockState *state, unsigned int count);
void _sceMpegError1(MpegMacroblockState *state, const char *format, int value);

static const char invalidAddressIncrement[] = "Invalid macroblock_address_increment code(0x%08x)";

/* a VDEC by the given table: its value, and the bits the IPU holds after it */
static inline int decodeVlc(MpegMacroblockState *state, unsigned int table)
{
    unsigned int command = SCE_IPU_VDEC | table << 26;
    long result;
    unsigned int bitPosition;
    long top;

    *IPU_CMD = command;
    state->ipuCommand = command & IPU_CMD_CODE_M;
    state->refreshBits = 0;
    result = _sceMpegWaitIpuIdle64(state);
    bitPosition = *IPU_BP;
    top = *(const volatile long *)IPU_TOP;
    state->bits = top;
    if (top < 0)
        state->bitCount = (32 - (bitPosition & 31)) & 31;
    else
        state->bitCount = 32;
    state->macroblockError = (int)result == 0;
    return (short)result;
}

/* macroblock_address_increment, escapes and (MPEG-2) stuffing included */
int _sceMpegMbAddressIncrement(MpegMacroblockState *state)
{
    int increment = 0;
    int more;

    do
    {
        unsigned int code;
        unsigned int bits;

        _waitIpuIdle(state);
        code = decodeVlc(state, SCE_IPU_VDEC_MBAI);
        switch (code)
        {
        case 34: /* macroblock_stuffing */
            more = 1;
            break;
        case 35: /* macroblock_escape */
            more = 1;
            increment += 33;
            break;
        case 0:
            bits = _sceMpegPeepBit(state, 11);
            if (state->mpeg2 && bits == 15)
            {
                flushMacroblockBits(state, 11);
                more = 1;
                break;
            }
            _sceMpegError1(state, invalidAddressIncrement, code);
            state->macroblockError = 1;
            return 1;
        default:
            increment += code;
            more = 0;
            break;
        }
    } while (more);
    return increment;
}
