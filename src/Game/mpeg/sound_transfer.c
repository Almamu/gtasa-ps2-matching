/* libsdr's sdr_cb.o's .data: the IOP's interrupt callbacks' handlers, their arguments and $gp, and the callback
   thread's id. The game has it without the object's code (the link left out sdr_cb.o's .text, which nothing calls),
   so it isn't linked from libsdr.a as sdr_main.o is (config/libraries/mpeg/libsdr.yaml). */
unsigned int _sce_sdr_transIntr0Hdr = 0, _sce_sdr_transIntr1Hdr = 0, _sce_sdr_spu2IntrHdr = 0;
unsigned int _sce_sdr_transIntr0Arg = 0, _sce_sdr_transIntr1Arg = 0, _sce_sdr_spu2IntrArg = 0;
void *_sce_sdr_transIntr0Gp = 0, *_sce_sdr_transIntr1Gp = 0, *_sce_sdr_spu2IntrGp = 0;
/* a static in sdr_cb.o, which nothing in the game refers to */
int _sce_sdr_cb_thid = -1;
