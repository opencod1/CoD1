/* trees.c -- output deflated data using Huffman coding (zlib 1.1.4) */

#include "../qcommon/qcommon.h"
#include "zlib_types.h"

/* trees.h: extra bits for each length code. */
static const int extra_lbits[29] = {
	0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
	3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
};

/* trees.h: extra bits for each distance code. */
static const int extra_dbits[30] = {
	 0,  0,  0,  0,  1,  1,  2,  2,  3,  3,  4,  4,  5,  5,  6,  6,
	 7,  7,  8,  8,  9,  9, 10, 10, 11, 11, 12, 12, 13, 13
};

/* trees.c: extra bits for each bit length code (`local` there). */
static const int extra_blbits[19] =
	{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 3, 7 };

/* trees.c: order of the bit length code lengths. */
static const unsigned char bl_order[19] = {
	16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
};

/* trees.h: the fixed literal/length tree, {code, len}. */
static const ct_data static_ltree[288] = {
	{ 12, 8}, {140, 8}, { 76, 8}, {204, 8}, { 44, 8}, {172, 8}, {108, 8}, {236, 8},
	{ 28, 8}, {156, 8}, { 92, 8}, {220, 8}, { 60, 8}, {188, 8}, {124, 8}, {252, 8},
	{  2, 8}, {130, 8}, { 66, 8}, {194, 8}, { 34, 8}, {162, 8}, { 98, 8}, {226, 8},
	{ 18, 8}, {146, 8}, { 82, 8}, {210, 8}, { 50, 8}, {178, 8}, {114, 8}, {242, 8},
	{ 10, 8}, {138, 8}, { 74, 8}, {202, 8}, { 42, 8}, {170, 8}, {106, 8}, {234, 8},
	{ 26, 8}, {154, 8}, { 90, 8}, {218, 8}, { 58, 8}, {186, 8}, {122, 8}, {250, 8},
	{  6, 8}, {134, 8}, { 70, 8}, {198, 8}, { 38, 8}, {166, 8}, {102, 8}, {230, 8},
	{ 22, 8}, {150, 8}, { 86, 8}, {214, 8}, { 54, 8}, {182, 8}, {118, 8}, {246, 8},
	{ 14, 8}, {142, 8}, { 78, 8}, {206, 8}, { 46, 8}, {174, 8}, {110, 8}, {238, 8},
	{ 30, 8}, {158, 8}, { 94, 8}, {222, 8}, { 62, 8}, {190, 8}, {126, 8}, {254, 8},
	{  1, 8}, {129, 8}, { 65, 8}, {193, 8}, { 33, 8}, {161, 8}, { 97, 8}, {225, 8},
	{ 17, 8}, {145, 8}, { 81, 8}, {209, 8}, { 49, 8}, {177, 8}, {113, 8}, {241, 8},
	{  9, 8}, {137, 8}, { 73, 8}, {201, 8}, { 41, 8}, {169, 8}, {105, 8}, {233, 8},
	{ 25, 8}, {153, 8}, { 89, 8}, {217, 8}, { 57, 8}, {185, 8}, {121, 8}, {249, 8},
	{  5, 8}, {133, 8}, { 69, 8}, {197, 8}, { 37, 8}, {165, 8}, {101, 8}, {229, 8},
	{ 21, 8}, {149, 8}, { 85, 8}, {213, 8}, { 53, 8}, {181, 8}, {117, 8}, {245, 8},
	{ 13, 8}, {141, 8}, { 77, 8}, {205, 8}, { 45, 8}, {173, 8}, {109, 8}, {237, 8},
	{ 29, 8}, {157, 8}, { 93, 8}, {221, 8}, { 61, 8}, {189, 8}, {125, 8}, {253, 8},
	{ 19, 9}, {275, 9}, {147, 9}, {403, 9}, { 83, 9}, {339, 9}, {211, 9}, {467, 9},
	{ 51, 9}, {307, 9}, {179, 9}, {435, 9}, {115, 9}, {371, 9}, {243, 9}, {499, 9},
	{ 11, 9}, {267, 9}, {139, 9}, {395, 9}, { 75, 9}, {331, 9}, {203, 9}, {459, 9},
	{ 43, 9}, {299, 9}, {171, 9}, {427, 9}, {107, 9}, {363, 9}, {235, 9}, {491, 9},
	{ 27, 9}, {283, 9}, {155, 9}, {411, 9}, { 91, 9}, {347, 9}, {219, 9}, {475, 9},
	{ 59, 9}, {315, 9}, {187, 9}, {443, 9}, {123, 9}, {379, 9}, {251, 9}, {507, 9},
	{  7, 9}, {263, 9}, {135, 9}, {391, 9}, { 71, 9}, {327, 9}, {199, 9}, {455, 9},
	{ 39, 9}, {295, 9}, {167, 9}, {423, 9}, {103, 9}, {359, 9}, {231, 9}, {487, 9},
	{ 23, 9}, {279, 9}, {151, 9}, {407, 9}, { 87, 9}, {343, 9}, {215, 9}, {471, 9},
	{ 55, 9}, {311, 9}, {183, 9}, {439, 9}, {119, 9}, {375, 9}, {247, 9}, {503, 9},
	{ 15, 9}, {271, 9}, {143, 9}, {399, 9}, { 79, 9}, {335, 9}, {207, 9}, {463, 9},
	{ 47, 9}, {303, 9}, {175, 9}, {431, 9}, {111, 9}, {367, 9}, {239, 9}, {495, 9},
	{ 31, 9}, {287, 9}, {159, 9}, {415, 9}, { 95, 9}, {351, 9}, {223, 9}, {479, 9},
	{ 63, 9}, {319, 9}, {191, 9}, {447, 9}, {127, 9}, {383, 9}, {255, 9}, {511, 9},
	{  0, 7}, { 64, 7}, { 32, 7}, { 96, 7}, { 16, 7}, { 80, 7}, { 48, 7}, {112, 7},
	{  8, 7}, { 72, 7}, { 40, 7}, {104, 7}, { 24, 7}, { 88, 7}, { 56, 7}, {120, 7},
	{  4, 7}, { 68, 7}, { 36, 7}, {100, 7}, { 20, 7}, { 84, 7}, { 52, 7}, {116, 7},
	{  3, 8}, {131, 8}, { 67, 8}, {195, 8}, { 35, 8}, {163, 8}, { 99, 8}, {227, 8}
};

/* trees.h: the fixed distance tree, {code, len}. */
static const ct_data static_dtree[30] = {
	{ 0, 5}, {16, 5}, { 8, 5}, {24, 5}, { 4, 5}, {20, 5}, {12, 5}, {28, 5},
	{ 2, 5}, {18, 5}, {10, 5}, {26, 5}, { 6, 5}, {22, 5}, {14, 5}, {30, 5},
	{ 1, 5}, {17, 5}, { 9, 5}, {25, 5}, { 5, 5}, {21, 5}, {13, 5}, {29, 5},
	{ 3, 5}, {19, 5}, {11, 5}, {27, 5}, { 7, 5}, {23, 5}
};

/* trees.h: distance -> dist code.  [0..255] for distances 0..255, [256..511]
 * for (dist >> 7), which is d_code()'s upper half. */
const unsigned char _dist_code[512] = {
	 0,  1,  2,  3,  4,  4,  5,  5,  6,  6,  6,  6,  7,  7,  7,  7,  8,  8,  8,  8,
	 8,  8,  8,  8,  9,  9,  9,  9,  9,  9,  9,  9, 10, 10, 10, 10, 10, 10, 10, 10,
	10, 10, 10, 10, 10, 10, 10, 10, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
	11, 11, 11, 11, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
	12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 13, 13, 13, 13,
	13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13,
	13, 13, 13, 13, 13, 13, 13, 13, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14,
	14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14,
	14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14,
	14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 15, 15, 15, 15, 15, 15, 15, 15,
	15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
	15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
	15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,  0,  0, 16, 17,
	18, 18, 19, 19, 20, 20, 20, 20, 21, 21, 21, 21, 22, 22, 22, 22, 22, 22, 22, 22,
	23, 23, 23, 23, 23, 23, 23, 23, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24,
	24, 24, 24, 24, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25,
	26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26,
	26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 27, 27, 27, 27, 27, 27, 27, 27,
	27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27,
	27, 27, 27, 27, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
	28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
	28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
	28, 28, 28, 28, 28, 28, 28, 28, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
	29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
	29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
	29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29
};

/* trees.h: match length - MIN_MATCH -> length code. */
const unsigned char _length_code[256] = {
	 0,  1,  2,  3,  4,  5,  6,  7,  8,  8,  9,  9, 10, 10, 11, 11, 12, 12, 12, 12,
	13, 13, 13, 13, 14, 14, 14, 14, 15, 15, 15, 15, 16, 16, 16, 16, 16, 16, 16, 16,
	17, 17, 17, 17, 17, 17, 17, 17, 18, 18, 18, 18, 18, 18, 18, 18, 19, 19, 19, 19,
	19, 19, 19, 19, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20,
	21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 22, 22, 22, 22,
	22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 23, 23, 23, 23, 23, 23, 23, 23,
	23, 23, 23, 23, 23, 23, 23, 23, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24,
	24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24,
	25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25,
	25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 26, 26, 26, 26, 26, 26, 26, 26,
	26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26,
	26, 26, 26, 26, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27,
	27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 28
};

/* trees.h: first normalized length for each code (0 = MIN_MATCH). */
static const int base_length[29] = {
	  0,   1,   2,   3,   4,   5,   6,   7,   8,  10,  12,  14,  16,  20,  24,
	 28,  32,  40,  48,  56,  64,  80,  96, 112, 128, 160, 192, 224,   0
};

/* trees.h: first normalized distance for each code (0 = distance of 1). */
static const int base_dist[30] = {
	    0,     1,     2,     3,     4,     6,     8,    12,    16,    24,
	   32,    48,    64,    96,   128,   192,   256,   384,   512,   768,
	 1024,  1536,  2048,  3072,  4096,  6144,  8192, 12288, 16384, 24576
};

/* static_l_desc */
static static_tree_desc static_l_desc = {
	static_ltree, extra_lbits, 257, 286, 15
};

/* static_d_desc */
static static_tree_desc static_d_desc = {
	static_dtree, extra_dbits, 0, 30, 15
};

/* static_bl_desc */
static static_tree_desc static_bl_desc = {
	(const ct_data *)0, extra_blbits, 0, 19, 7
};

short *init_block( deflate_state *s );

int    build_bl_tree( deflate_state *s );
deflate_state *send_all_trees( deflate_state *s, int lcodes, int dcodes, int blcodes );
void   compress_block( deflate_state *s, const ct_data *ltree, const ct_data *dtree );
deflate_state *copy_block( deflate_state *s, char *buf, unsigned len, int header );
int    _tr_tally( deflate_state *s, unsigned dist, unsigned lc );
unsigned int bi_reverse( unsigned code, int len );
void   set_data_type( deflate_state *s );
deflate_state *bi_flush( deflate_state *s );
deflate_state *bi_windup( deflate_state *s );

void tr_static_init()
{
  ;
}

short *_tr_init(deflate_state *s)
{
  /* tr_static_init() is empty without GEN_TREES_H, so it is not called */
  s->l_desc.dyn_tree = s->dyn_ltree;
  s->l_desc.stat_desc = &static_l_desc;

  s->d_desc.dyn_tree = s->dyn_dtree;
  s->d_desc.stat_desc = &static_d_desc;

  s->bl_desc.dyn_tree = s->bl_tree;
  s->bl_desc.stat_desc = &static_bl_desc;

  s->bi_buf = 0;
  s->bi_valid = 0;
  s->last_eob_len = 8; /* enough lookahead for inflate */

  /* Initialize the first block of the first file: */
  return init_block(s);
}

/*
 * zlib 1.1.4 trees.c init_block.  zlib's returns nothing; this one returns the
 * cursor left one past the end of bl_tree, which _tr_init passes on.
 */
short *init_block( deflate_state *s )
{
	short  *p;
	int     n; /* iterates over tree elements */

	/* Initialize the trees.  Walked by pointer so that the cursor left
	 * behind can be returned. */
	p = (short *)&s->dyn_ltree[0].Freq;
	for ( n = L_CODES ; n ; n-- ) {
		*p = 0;
		p = (short *)( (char *)p + sizeof(ct_data) );
	}

	p = (short *)&s->dyn_dtree[0].Freq;
	for ( n = D_CODES ; n ; n-- ) {
		*p = 0;
		p = (short *)( (char *)p + sizeof(ct_data) );
	}

	p = (short *)&s->bl_tree[0].Freq;
	for ( n = BL_CODES ; n ; n-- ) {
		*p = 0;
		p = (short *)( (char *)p + sizeof(ct_data) );
	}

	s->static_len = 0;
	s->opt_len = 0;
	s->matches = 0;
	s->last_lit = 0;

	s->dyn_ltree[END_BLOCK].Freq = 1;

	return p;
}

/*
 * ---------------------------------------------------------------------------
 * zlib 1.1.4 trees.c / deflate.h local constants and macros (non-DEBUG
 * forms), used by the trees.c functions below.  deflate_state, ct_data and
 * tree_desc are in zlib_types.h.
 * ---------------------------------------------------------------------------
 */
#define MAX_BL_BITS 7   /* Bit length codes must not exceed MAX_BL_BITS bits */
#define REP_3_6      16 /* repeat previous bit length 3-6 times (2 bits of repeat count) */
#define REPZ_3_10    17 /* repeat a zero length 3-10 times  (3 bits of repeat count) */
#define REPZ_11_138  18 /* repeat a zero length 11-138 times  (7 bits of repeat count) */

#define STORED_BLOCK 0  /* zutil.h block types */
#define STATIC_TREES 1
#define DYN_TREES    2

#define Buf_size (8 * 2*sizeof(char))
/* Number of bits used within bi_buf. (bi_buf might be implemented on
 * more than 16 bits on some systems.) */

#define SMALLEST 1
/* Index within the heap array of least frequent node in the Huffman tree */

#define put_byte(s, c) {s->pending_buf[s->pending++] = (c);}

/* Output a short LSB first on the stream.
 * IN assertion: there is enough room in pendingBuf. */
#define put_short(s, w) {     put_byte(s, (uch)((w) & 0xff));     put_byte(s, (uch)((ush)(w) >> 8)); }

#define send_bits(s, value, length) { int len = length;  if (s->bi_valid > (int)Buf_size - len) {    int val = value;    s->bi_buf |= (val << s->bi_valid);    put_short(s, s->bi_buf);    s->bi_buf = (ush)val >> (Buf_size - s->bi_valid);    s->bi_valid += len - Buf_size;  } else {    s->bi_buf |= (value) << s->bi_valid;    s->bi_valid += len;  }}

#define send_code(s, c, tree) send_bits(s, tree[c].Code, tree[c].Len)
/* Send a code of the given tree. c and tree must not have side effects */

#define d_code(dist)    ((dist) < 256 ? _dist_code[dist] : _dist_code[256+((dist)>>7)])
/* Mapping from a distance to a distance code. dist is the distance - 1 and
 * must not have side effects. _dist_code[256] and _dist_code[257] are never
 * used. */

#define pqremove(s, tree, top) {    top = s->heap[SMALLEST];     s->heap[SMALLEST] = s->heap[s->heap_len--];     pqdownheap(s, tree, SMALLEST); }
/* Remove the smallest element from the heap and recreate the heap with
 * one less element. Updates heap and heap_len. */

#define smaller(tree, n, m, depth)    (tree[n].Freq < tree[m].Freq ||    (tree[n].Freq == tree[m].Freq && depth[n] <= depth[m]))
/* Compares to subtrees, using the tree depth as tie breaker when
 * the subtrees have equal frequency. This minimizes the worst case length. */

/*
 * Restore the heap property by moving down the tree starting at node k,
 * exchanging a node with the smallest of its two sons if necessary, stopping
 * when the heap property is re-established (each father smaller than its
 * two sons).
 */
void pqdownheap(deflate_state *s, ct_data *tree, int k)
{
  int v = s->heap[k];
  int j = k << 1;  /* left son of k */

  while ( j <= s->heap_len )
  {
    /* Set j to the smallest of the two sons: */
    if ( j < s->heap_len && smaller(tree, s->heap[j + 1], s->heap[j], s->depth) )
      j++;
    /* Exit if v is smaller than both sons */
    if ( smaller(tree, v, s->heap[j], s->depth) )
      break;
    /* Exchange v with the smallest son */
    s->heap[k] = s->heap[j];
    k = j;
    /* And continue down the tree, setting j to the left son of k */
    j <<= 1;
  }
  s->heap[k] = v;
}

/* zlib 1.1.4 trees.c gen_bitlen, with zlib's (s, desc) arguments swapped. */
void gen_bitlen(tree_desc *desc, deflate_state *s)
{
  ct_data *tree        = desc->dyn_tree;
  int max_code         = desc->max_code;
  const ct_data *stree = desc->stat_desc->static_tree;
  const int *extra     = desc->stat_desc->extra_bits;
  int base             = desc->stat_desc->extra_base;
  int max_length       = desc->stat_desc->max_length;
  int h;              /* heap index */
  int n, m;           /* iterate over the tree elements */
  int bits;           /* bit length */
  int xbits;          /* extra bits */
  ush f;              /* frequency */
  int overflow = 0;   /* number of elements with bit length too large */

  for ( bits = 0; bits <= MAX_BITS; bits++ ) s->bl_count[bits] = 0;

  /* In a first pass, compute the optimal bit lengths (which may
   * overflow in the case of the bit length tree).
   */
  tree[s->heap[s->heap_max]].Len = 0; /* root of the heap */

  for ( h = s->heap_max + 1; h < HEAP_SIZE; h++ )
  {
    n = s->heap[h];
    bits = tree[tree[n].Dad].Len + 1;
    if ( bits > max_length ) bits = max_length, overflow++;
    tree[n].Len = (ush)bits;
    /* We overwrite tree[n].Dad which is no longer needed */

    if ( n > max_code ) continue; /* not a leaf node */

    s->bl_count[bits]++;
    xbits = 0;
    if ( n >= base ) xbits = extra[n - base];
    f = tree[n].Freq;
    s->opt_len += (ulg)f * (bits + xbits);
    if ( stree ) s->static_len += (ulg)f * (stree[n].Len + xbits);
  }
  if ( overflow == 0 ) return;

  /* Find the first bit length which could increase: */
  do
  {
    bits = max_length - 1;
    while ( s->bl_count[bits] == 0 ) bits--;
    s->bl_count[bits]--;      /* move one leaf down the tree */
    s->bl_count[bits + 1] += 2; /* move one overflow item as its brother */
    s->bl_count[max_length]--;
    /* The brother of the overflow item also moves one step up,
     * but this does not affect bl_count[max_length]
     */
    overflow -= 2;
  }
  while ( overflow > 0 );

  /* Now recompute all bit lengths, scanning in increasing frequency.
   * h is still equal to HEAP_SIZE. (It is simpler to reconstruct all
   * lengths instead of fixing only the wrong ones. This idea is taken
   * from 'ar' written by Haruhiko Okumura.)
   */
  for ( bits = max_length; bits != 0; bits-- )
  {
    n = s->bl_count[bits];
    while ( n != 0 )
    {
      m = s->heap[--h];
      if ( m > max_code ) continue;
      if ( tree[m].Len != (unsigned)bits )
      {
        s->opt_len += ((long)bits - (long)tree[m].Len) * (long)tree[m].Freq;
        tree[m].Len = (ush)bits;
      }
      n--;
    }
  }
}

/* zlib 1.1.4 trees.c gen_codes, with the arguments in the reverse of zlib's
 * (tree, max_code, bl_count) order. */
void gen_codes(ush *bl_count, int max_code, ct_data *tree)
{
  ush next_code[MAX_BITS+1]; /* next code value for each bit length */
  ush code = 0;              /* running code value */
  int bits, n, len;          /* bit index, code index, code length */

  /* The distribution counts are first used to generate the code values
   * without bit reversal.
   */
  for ( bits = 1; bits <= MAX_BITS; bits++ )
  {
    next_code[bits] = code = (ush)((code + bl_count[bits - 1]) << 1);
  }
  for ( n = 0; n <= max_code; n++ )
  {
    len = tree[n].Len;
    if ( len == 0 )
      continue;
    /* Now reverse the bits */
    tree[n].Code = (ush)bi_reverse(next_code[len]++, len);
  }
}

void build_tree(deflate_state *s, tree_desc *desc)
{
  ct_data *tree        = desc->dyn_tree;
  const ct_data *stree = desc->stat_desc->static_tree;
  int elems            = desc->stat_desc->elems;
  int n, m;          /* iterate over heap elements */
  int max_code = -1; /* largest code with non zero frequency */
  int node;          /* new node being created */

  /* Construct the initial heap, with least frequent element in
   * heap[SMALLEST]. The sons of heap[n] are heap[2*n] and heap[2*n+1].
   * heap[0] is not used.
   */
  s->heap_len = 0, s->heap_max = HEAP_SIZE;

  for ( n = 0; n < elems; n++ )
  {
    if ( tree[n].Freq != 0 )
    {
      s->heap[++(s->heap_len)] = max_code = n;
      s->depth[n] = 0;
    }
    else
    {
      tree[n].Len = 0;
    }
  }

  /* The pkzip format requires that at least one distance code exists,
   * and that at least one bit should be sent even if there is only one
   * possible code. So to avoid special checks later on we force at least
   * two codes of non zero frequency.
   */
  while ( s->heap_len < 2 )
  {
    node = s->heap[++(s->heap_len)] = (max_code < 2 ? ++max_code : 0);
    tree[node].Freq = 1;
    s->depth[node] = 0;
    s->opt_len--; if ( stree ) s->static_len -= stree[node].Len;
    /* node is 0 or 1 so it does not have extra bits */
  }
  desc->max_code = max_code;

  /* The elements heap[heap_len/2+1 .. heap_len] are leaves of the tree,
   * establish sub-heaps of increasing lengths:
   */
  for ( n = s->heap_len / 2; n >= 1; n-- )
    pqdownheap(s, tree, n);

  /* Construct the Huffman tree by repeatedly combining the least two
   * frequent nodes.
   */
  node = elems;              /* next internal node of the tree */
  do
  {
    pqremove(s, tree, n);    /* n = node of least frequency */
    m = s->heap[SMALLEST];   /* m = node of next least frequency */

    s->heap[--(s->heap_max)] = n; /* keep the nodes sorted by frequency */
    s->heap[--(s->heap_max)] = m;

    /* Create a new node father of n and m */
    tree[node].Freq = tree[n].Freq + tree[m].Freq;
    s->depth[node] = (uch)((s->depth[n] >= s->depth[m] ? s->depth[n] : s->depth[m]) + 1);
    tree[n].Dad = tree[m].Dad = (ush)node;
    /* and insert the new node in the heap */
    s->heap[SMALLEST] = node++;
    pqdownheap(s, tree, SMALLEST);
  }
  while ( s->heap_len >= 2 );

  s->heap[--(s->heap_max)] = s->heap[SMALLEST];

  /* At this point, the fields freq and dad are set. We can now
   * generate the bit lengths.
   */
  gen_bitlen(desc, s);

  /* The field len is now set, we can generate the bit codes */
  gen_codes(s->bl_count, max_code, tree);
}

void scan_tree(deflate_state *s, ct_data *tree, int max_code)
{
  int n;                     /* iterates over all tree elements */
  int prevlen = -1;          /* last emitted length */
  int curlen;                /* length of current code */
  int nextlen = tree[0].Len; /* length of next code */
  int count = 0;             /* repeat count of the current code */
  int max_count = 7;         /* max repeat count */
  int min_count = 4;         /* min repeat count */

  if ( nextlen == 0 )
    max_count = 138, min_count = 3;
  tree[max_code + 1].Len = (ush)0xffff; /* guard */

  for ( n = 0; n <= max_code; n++ )
  {
    curlen = nextlen;
    nextlen = tree[n + 1].Len;
    if ( ++count < max_count && curlen == nextlen )
    {
      continue;
    }
    else if ( count < min_count )
    {
      s->bl_tree[curlen].Freq += count;
    }
    else if ( curlen != 0 )
    {
      if ( curlen != prevlen )
        s->bl_tree[curlen].Freq++;
      s->bl_tree[REP_3_6].Freq++;
    }
    else if ( count <= 10 )
    {
      s->bl_tree[REPZ_3_10].Freq++;
    }
    else
    {
      s->bl_tree[REPZ_11_138].Freq++;
    }
    count = 0;
    prevlen = curlen;
    if ( nextlen == 0 )
    {
      max_count = 138, min_count = 3;
    }
    else if ( curlen == nextlen )
    {
      max_count = 6, min_count = 3;
    }
    else
    {
      max_count = 7, min_count = 4;
    }
  }
}

deflate_state *send_tree(deflate_state *s, ct_data *tree, int max_code)
{
  int n;                     /* iterates over all tree elements */
  int prevlen = -1;          /* last emitted length */
  int curlen;                /* length of current code */
  int nextlen = tree[0].Len; /* length of next code */
  int count = 0;             /* repeat count of the current code */
  int max_count = 7;         /* max repeat count */
  int min_count = 4;         /* min repeat count */

  /* tree[max_code+1].Len = -1; */  /* guard already set */
  if ( nextlen == 0 ) max_count = 138, min_count = 3;

  for ( n = 0; n <= max_code; n++ )
  {
    curlen = nextlen; nextlen = tree[n + 1].Len;
    if ( ++count < max_count && curlen == nextlen )
    {
      continue;
    }
    else if ( count < min_count )
    {
      do { send_code(s, curlen, s->bl_tree); } while ( --count != 0 );
    }
    else if ( curlen != 0 )
    {
      if ( curlen != prevlen )
      {
        send_code(s, curlen, s->bl_tree); count--;
      }
      send_code(s, REP_3_6, s->bl_tree); send_bits(s, count - 3, 2);
    }
    else if ( count <= 10 )
    {
      send_code(s, REPZ_3_10, s->bl_tree); send_bits(s, count - 3, 3);
    }
    else
    {
      send_code(s, REPZ_11_138, s->bl_tree); send_bits(s, count - 11, 7);
    }
    count = 0;
    prevlen = curlen;
    if ( nextlen == 0 )
    {
      max_count = 138, min_count = 3;
    }
    else if ( curlen == nextlen )
    {
      max_count = 6, min_count = 3;
    }
    else
    {
      max_count = 7, min_count = 4;
    }
  }
  return s;
}

/*
 * zlib 1.1.4 trees.c build_bl_tree: scan both literal and distance trees for
 * repeat runs, build the bit-length tree, and find the last bit-length code
 * with a non-zero length in bl_order to decide how many to send.  Returns
 * that index, max_blindex.
 */
int build_bl_tree( deflate_state *s )
{
	int max_blindex;  /* index of last bit length code of non zero freq */

	/* Determine the bit length frequencies for literal and distance trees */
	scan_tree( s, s->dyn_ltree, s->l_desc.max_code );
	scan_tree( s, s->dyn_dtree, s->d_desc.max_code );

	/* Build the bit length tree: */
	build_tree( s, &s->bl_desc );
	/* opt_len now includes the length of the tree representations, except
	 * the lengths of the bit lengths codes and the 5+5+4 bits for the counts.
	 */

	/* Determine the number of bit length codes to send. The pkzip format
	 * requires that at least 4 bit length codes be sent. (appnote.txt says
	 * 3 but the actual value used is 4.)
	 */
	for ( max_blindex = BL_CODES-1; max_blindex >= 3; max_blindex-- ) {
		if ( s->bl_tree[bl_order[max_blindex]].Len != 0 ) {
			break;
		}
	}

	/* Update opt_len to include the bit length tree and counts */
	s->opt_len += 3 * ( max_blindex + 1 ) + 5 + 5 + 4;
	return max_blindex;
}

/*
 * zlib 1.1.4 trees.c send_all_trees: send the header for a dynamic block --
 * HLIT (lcodes-257, 5 bits), HDIST (dcodes-1, 5), HCLEN (blcodes-4, 4), the
 * bit-length code lengths in bl_order order (3 bits each), then the literal
 * and distance trees in run-length form.
 */
deflate_state *send_all_trees( deflate_state *s, int lcodes, int dcodes, int blcodes )
{
	int rank;                    /* index in bl_order */

	send_bits( s, lcodes - 257, 5 );   /* not +255 as stated in appnote.txt */
	send_bits( s, dcodes - 1, 5 );
	send_bits( s, blcodes - 4, 4 );    /* not -3 as stated in appnote.txt */
	for ( rank = 0; rank < blcodes; rank++ ) {
		send_bits( s, s->bl_tree[bl_order[rank]].Len, 3 );
	}

	send_tree( s, s->dyn_ltree, lcodes - 1 );          /* literal tree */
	return send_tree( s, s->dyn_dtree, dcodes - 1 );   /* distance tree */
}

/* eof comes ahead of buf and stored_len here, unlike zlib's _tr_stored_block. */
deflate_state *_tr_stored_block(deflate_state *s, int eof, char *buf, ulg stored_len)
{
  send_bits(s, (STORED_BLOCK << 1) + eof, 3);  /* send block type */
  return copy_block(s, buf, (unsigned)stored_len, 1); /* with header */
}

deflate_state *_tr_align(deflate_state *s)
{
  send_bits(s, STATIC_TREES << 1, 3);
  send_code(s, END_BLOCK, static_ltree);
  bi_flush(s);
  /* Of the 10 bits for the empty block, we have already sent
   * (10 - bi_valid) bits. The lookahead for the last real code (before
   * the EOB of the previous block) was thus at least one plus the length
   * of the EOB plus what we have just sent of the empty static block.
   */
  if ( 1 + s->last_eob_len + 10 - s->bi_valid < 9 )
  {
    send_bits(s, STATIC_TREES << 1, 3);
    send_code(s, END_BLOCK, static_ltree);
    bi_flush(s);
  }
  s->last_eob_len = 7;
  return s;
}

void _tr_flush_block(deflate_state *s, char *buf, ulg stored_len, int eof)
{
  ulg opt_lenb, static_lenb; /* opt_len and static_len in bytes */
  int max_blindex = 0;  /* index of last bit length code of non zero freq */

  /* Build the Huffman trees unless a stored block is forced */
  if ( s->level > 0 )
  {
    /* Check if the file is ascii or binary */
    if ( s->data_type == Z_UNKNOWN ) set_data_type(s);

    /* Construct the literal and distance trees */
    build_tree(s, &s->l_desc);
    build_tree(s, &s->d_desc);
    /* At this point, opt_len and static_len are the total bit lengths of
     * the compressed block data, excluding the tree representations.
     */

    /* Build the bit length tree for the above two trees, and get the index
     * in bl_order of the last bit length code to send.
     */
    max_blindex = build_bl_tree(s);

    /* Determine the best encoding. Compute first the block length in bytes*/
    opt_lenb = (s->opt_len + 3 + 7) >> 3;
    static_lenb = (s->static_len + 3 + 7) >> 3;

    if ( static_lenb <= opt_lenb ) opt_lenb = static_lenb;
  }
  else
  {
    opt_lenb = static_lenb = stored_len + 5; /* force a stored block */
  }

  if ( stored_len + 4 <= opt_lenb && buf != (char *)0 )
  {
    /* 4: two words for the lengths
     * The test buf != NULL is only necessary if LIT_BUFSIZE > WSIZE.
     * Otherwise we can't have processed more than WSIZE input bytes since
     * the last block flush, because compression would have been
     * successful. If LIT_BUFSIZE <= WSIZE, it is never too late to
     * transform a block into a stored block.
     */
    _tr_stored_block(s, eof, buf, stored_len);
  }
  else if ( static_lenb == opt_lenb )
  {
    send_bits(s, (STATIC_TREES << 1) + eof, 3);
    compress_block(s, static_ltree, static_dtree);
  }
  else
  {
    send_bits(s, (DYN_TREES << 1) + eof, 3);
    send_all_trees(s, s->l_desc.max_code + 1, s->d_desc.max_code + 1, max_blindex + 1);
    compress_block(s, s->dyn_ltree, s->dyn_dtree);
  }
  init_block(s);

  if ( eof )
  {
    bi_windup(s);
  }
}

/*
 * zlib 1.1.4 trees.c _tr_tally: record a literal (dist == 0, lc = the byte)
 * or a match (dist = distance, lc = length - MIN_MATCH) in the l_buf/d_buf
 * pending-symbol buffers and bump its frequency.  Returns true when the buffer
 * is full and the caller must flush the block.
 */
int _tr_tally( deflate_state *s, unsigned dist, unsigned lc )
{
	s->d_buf[s->last_lit] = (ush)dist;
	s->l_buf[s->last_lit] = (uch)lc;
	s->last_lit += 1;

	if ( dist == 0 ) {
		/* lc is the unmatched char */
		s->dyn_ltree[lc].Freq++;
	} else {
		s->matches++;
		/* Here, lc is the match length - MIN_MATCH */
		dist--;             /* dist = match distance - 1 */
		s->dyn_ltree[_length_code[lc] + LITERALS + 1].Freq++;
		s->dyn_dtree[d_code(dist)].Freq++;
	}

	return ( s->last_lit == s->lit_bufsize - 1 );
}

/*
 * zlib 1.1.4 trees.c compress_block: emit every pending symbol from
 * l_buf/d_buf with the given literal and distance trees (the static pair or the
 * block's dynamic pair -- _tr_flush_block calls it both ways), then END_BLOCK,
 * and remember END_BLOCK's length in last_eob_len for _tr_align.
 */
void compress_block( deflate_state *s, const ct_data *ltree, const ct_data *dtree )
{
	unsigned        dist;       /* distance of matched string */
	int             lc;         /* match length or unmatched char (if dist == 0) */
	unsigned        lx = 0;     /* running index in l_buf */
	unsigned        code;       /* the code to send */
	int             extra;      /* number of extra bits to send */

	if ( s->last_lit != 0 ) do {
		dist = s->d_buf[lx];
		lc = s->l_buf[lx++];
		if ( dist == 0 ) {
			send_code( s, lc, ltree );   /* send a literal byte */
		} else {
			/* Here, lc is the match length - MIN_MATCH */
			code = _length_code[lc];
			send_code( s, code + LITERALS + 1, ltree );   /* send the length code */
			extra = extra_lbits[code];
			if ( extra != 0 ) {
				lc -= base_length[code];
				send_bits( s, lc, extra );       /* send the extra length bits */
			}
			dist--; /* dist is now the match distance - 1 */
			code = d_code( dist );

			send_code( s, code, dtree );       /* send the distance code */
			extra = extra_dbits[code];
			if ( extra != 0 ) {
				dist -= base_dist[code];
				send_bits( s, dist, extra );   /* send the extra distance bits */
			}
		} /* literal or match pair ? */
	} while ( lx < s->last_lit );

	send_code( s, END_BLOCK, ltree );
	s->last_eob_len = ltree[END_BLOCK].Len;
}

void set_data_type(deflate_state *s)
{
  int n = 0;
  unsigned ascii_freq = 0;
  unsigned bin_freq = 0;
  while ( n < 7 )        bin_freq += s->dyn_ltree[n++].Freq;
  while ( n < 128 )    ascii_freq += s->dyn_ltree[n++].Freq;
  while ( n < LITERALS ) bin_freq += s->dyn_ltree[n++].Freq;
  s->data_type = (Byte)(bin_freq > (ascii_freq >> 2) ? Z_BINARY : Z_ASCII);
}

unsigned int bi_reverse(unsigned code, int len)
{
  register unsigned res = 0;
  do
  {
    res |= code & 1;
    code >>= 1, res <<= 1;
  }
  while ( --len > 0 );
  return res >> 1;
}

deflate_state *bi_flush(deflate_state *s)
{
  if ( s->bi_valid == 16 )
  {
    put_short(s, s->bi_buf);
    s->bi_buf = 0;
    s->bi_valid = 0;
  }
  else if ( s->bi_valid >= 8 )
  {
    put_byte(s, (Byte)s->bi_buf);
    s->bi_buf >>= 8;
    s->bi_valid -= 8;
  }
  return s;
}

deflate_state *bi_windup(deflate_state *s)
{
  if ( s->bi_valid > 8 )
  {
    put_short(s, s->bi_buf);
    s->bi_buf = 0;
    s->bi_valid = 0;
  }
  else if ( s->bi_valid > 0 )
  {
    put_byte(s, (Byte)s->bi_buf);
    s->bi_buf = 0;
    s->bi_valid = 0;
  }
  else
  {
    s->bi_buf = 0;
    s->bi_valid = 0;
  }
  return s;
}

/*
 * zlib 1.1.4 trees.c copy_block: copy a stored block into pending_buf,
 * optionally preceded by the LEN / NLEN header, after aligning to a byte
 * boundary.  Called only by _tr_stored_block, with header = 1.
 */
deflate_state *copy_block( deflate_state *s, char *buf, unsigned len, int header )
{
	bi_windup( s );                            /* align on byte boundary */
	s->last_eob_len = 8; /* enough lookahead for inflate */

	if ( header ) {
		put_short( s, (ush)len );
		put_short( s, (ush)~len );
	}
	while ( len-- ) {
		put_byte( s, *buf++ );
	}
	return s;
}
