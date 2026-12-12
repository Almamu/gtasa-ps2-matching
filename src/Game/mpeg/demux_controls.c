typedef struct sceMpeg sceMpeg;

/* sceMpegDemuxPssRing is still provided by the overlay at 0x00898550. */
int func_00898550(sceMpeg *mpeg, unsigned char *data, int size,
                  unsigned char *ring, int ringSize);

int sceMpegDemuxPss(sceMpeg *mpeg, unsigned char *data, int size)
{
    return func_00898550(mpeg, data, size, 0, -1);
}
