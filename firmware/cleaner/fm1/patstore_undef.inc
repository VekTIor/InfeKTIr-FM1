/* (patstore.inc: the bank store's own names again) */
#undef bk_addr
#undef bk_body
#undef bk_commit
#undef bk_crc
#undef bk_cur
#undef bk_flush
#undef bk_free
#undef bk_gen
#undef bk_head
#undef bk_init
#undef bk_len
#undef bk_nw
#undef bk_ocrc
#undef bk_ok
#undef bk_ol
#undef bk_open
#undef bk_open1
#undef bk_opg
#undef bk_oseq
#undef bk_ow
#undef bk_page
#undef bk_pg
#undef bk_ph
#undef bk_prog
#undef bk_read
#undef bk_stage
#undef bk_type
#undef bk_used
#undef bk_hdr_t
#undef BK_LO
#undef BK_HI
#undef BK_NLOG
#undef BK_NOLD
#undef BK_OBJ0
#define BK_LO 0xA5000u
#define BK_HI 0xDC000u
#define BK_OBJ0 OBJ_UB0
#ifdef SY_TI_X
#define BK_NLOG (UB_BANKS * UB_OBJS + UB_BANKS + WF_SECS)
#else
#define BK_NLOG (UB_BANKS * UB_OBJS)
#endif
#define BK_NOLD (UB_BANKS_OLD * UB_OBJS)
