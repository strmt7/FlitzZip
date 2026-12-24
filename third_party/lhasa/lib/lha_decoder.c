/*

Copyright (c) 2011, 2012, Simon Howard

Permission to use, copy, modify, and/or distribute this software
for any purpose with or without fee is hereby granted, provided
that the above copyright notice and this permission notice appear
in all copies.

THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL
WARRANTIES WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE
AUTHOR BE LIABLE FOR ANY SPECIAL, DIRECT, INDIRECT, OR
CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM
LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT,
NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN
CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.

 */

#include <stdlib.h>
#include <string.h>
#include <limits.h>

#include "crc16.h"
#include "lha_decoder.h"
#include "lhasa_compat.h"

// Null decoder, used for -lz4-, -lh0-, -pm0-:
extern const LHADecoderType lha_null_decoder;

// LArc compression algorithms:
extern const LHADecoderType lha_lz5_decoder;
extern const LHADecoderType lha_lzs_decoder;

// LHarc compression algorithms:
extern const LHADecoderType lha_lh1_decoder;
extern const LHADecoderType lha_lh4_decoder;
extern const LHADecoderType lha_lh5_decoder;
extern const LHADecoderType lha_lh6_decoder;
extern const LHADecoderType lha_lh7_decoder;
extern const LHADecoderType lha_lhx_decoder;
extern const LHADecoderType lha_lk7_decoder;

// PMarc compression algorithms:
extern const LHADecoderType lha_pm1_decoder;
extern const LHADecoderType lha_pm2_decoder;

static const struct {
	const char *name;
	const LHADecoderType *dtype;
} decoders[] = {
	{ "-lz4-", &lha_null_decoder },
	{ "-lz5-", &lha_lz5_decoder },
	{ "-lzs-", &lha_lzs_decoder },
	{ "-lh0-", &lha_null_decoder },
	{ "-lh1-", &lha_lh1_decoder },
	{ "-lh4-", &lha_lh4_decoder },
	{ "-lh5-", &lha_lh5_decoder },
	{ "-lh6-", &lha_lh6_decoder },
	{ "-lh7-", &lha_lh7_decoder },
	{ "-lhx-", &lha_lhx_decoder },
	{ "-lk7-", &lha_lk7_decoder },
	{ "-pm0-", &lha_null_decoder },
	{ "-pm1-", &lha_pm1_decoder },
	{ "-pm2-", &lha_pm2_decoder },
};

#undef lha_decoder_new

// The "actual" lha_decoder_new; code gets #define-renamed to use this.
LHADecoder *lha_decoder_new64(const LHADecoderType *dtype,
                              LHADecoderCallback callback,
                              void *callback_data,
                              uint64_t stream_length)
{
	LHADecoder *decoder;
	void *extra_data;

	// Space is allocated together: the LHADecoder structure,
	// then the private data area used by the algorithm,
	// followed by the output buffer,

	decoder = calloc(1, sizeof(LHADecoder) + dtype->extra_size
	                        + dtype->max_read);

	if (decoder == NULL) {
		return NULL;
	}

	decoder->dtype = dtype;
	decoder->progress_callback = NULL;
	decoder->last_block = UINT_MAX;
	decoder->outbuf_pos = 0;
	decoder->outbuf_len = 0;
	decoder->stream_pos = 0;
	decoder->stream_length = stream_length;
	decoder->decoder_failed = 0;
	decoder->crc = 0;

	// Private data area follows the structure.

	extra_data = decoder + 1;
	decoder->outbuf = ((uint8_t *) extra_data) + dtype->extra_size;

	if (dtype->init != NULL
	 && !dtype->init(extra_data, callback, callback_data)) {
		free(decoder);
		return NULL;
	}

	return decoder;
}

// This is the old version of lha_decoder_new, retained for ABI
// compatibility purposes.
LHADecoder *lha_decoder_new(const LHADecoderType *dtype,
                            LHADecoderCallback callback,
                            void *callback_data,
                            size_t stream_length)
{
	return lha_decoder_new64(dtype, callback, callback_data,
	                         stream_length);
}

const LHADecoderType *lha_decoder_for_name(const char *name)
{
	unsigned int i;

	for (i = 0; i < sizeof(decoders) / sizeof(*decoders); ++i) {
		if (!strcmp(name, decoders[i].name)) {
			return decoders[i].dtype;
		}
	}

	// Unknown?

	return NULL;
}

void lha_decoder_free(LHADecoder *decoder)
{
	if (decoder->dtype->free != NULL) {
		decoder->dtype->free(decoder + 1);
	}

	free(decoder);
}

// Round up a byte count without adding to a potentially maximal value.
static uint64_t progress_block_count(uint64_t bytes, uint64_t width)
{
	return bytes / width + (bytes % width != 0);
}

// Check if the stream has progressed far enough that the progress callback
// should be invoked again.

static void check_progress_callback(LHADecoder *decoder)
{
	unsigned int block;

	if (decoder->progress_callback == NULL
	 || decoder->stream_pos > decoder->stream_length) {
		return;
	}

	// Monitor initialization bounds the total below UINT_MAX, including
	// the initial zero notification. The current count cannot exceed it.
	block = (unsigned int) progress_block_count(decoder->stream_pos,
	                                             decoder->block_size);

	// Notify only forward progress. Handle the initial sentinel explicitly
	// and stop if a callback disables reporting.
	while (decoder->progress_callback != NULL
	    && (decoder->last_block == UINT_MAX
	     || decoder->last_block < block)) {
		if (decoder->last_block == UINT_MAX) {
			decoder->last_block = 0;
		} else {
			++decoder->last_block;
		}
		decoder->progress_callback(decoder->last_block,
		                           decoder->total_blocks,
		                           decoder->progress_callback_data);
	}
}

void lha_decoder_monitor(LHADecoder *decoder,
                         LHADecoderProgressCallback callback,
                         void *callback_data)
{
	uint64_t max_blocks = UINT64_C(131072);
	uint64_t minimum_width;

	decoder->progress_callback = callback;
	decoder->progress_callback_data = callback_data;
	if (callback == NULL) {
		return;
	}

	// Keep the public unsigned callback counters and reserve UINT_MAX
	// for the initial sentinel. The opaque decoder owns the 64-bit width.
	if (max_blocks >= UINT_MAX) {
		max_blocks = UINT_MAX - 1;
	}

	// Round up first: even a partial final block must fit the limit.
	// The minimum is at most ceil(UINT64_MAX / max_blocks), well below
	// half of UINT64_MAX; doubling a width below that minimum is safe.
	minimum_width = progress_block_count(decoder->stream_length,
	                                     max_blocks);
	decoder->block_size = decoder->dtype->block_size;
	if (decoder->block_size == 0) {
		decoder->block_size = 1;
	}
	while (decoder->block_size < minimum_width) {
		decoder->block_size *= 2;
	}

	decoder->total_blocks = (unsigned int)
	    progress_block_count(decoder->stream_length, decoder->block_size);

	check_progress_callback(decoder);
}

size_t lha_decoder_read(LHADecoder *decoder, uint8_t *buf, size_t buf_len)
{
	size_t filled, bytes;

	// When we reach the end of the stream, we must truncate the
	// decompressed data at exactly the right point (stream_length),
	// or we may read a few extra false byte(s) by mistake.
	// Reduce buf_len when we get to the end to limit it to the
	// real number of remaining characters.

	if (decoder->stream_pos > decoder->stream_length) {
		decoder->decoder_failed = 1;
		return 0;
	}
	if (buf_len > decoder->stream_length - decoder->stream_pos) {
		buf_len = (size_t) (decoder->stream_length - decoder->stream_pos);
	}

	// Try to fill up the buffer that has been passed with as much
	// data as possible. Each call to read() will fill up outbuf
	// with some data; this is then copied into buf, with some
	// data left at the end for the next call.

	filled = 0;

	while (filled < buf_len) {

		// Try to empty out some of the output buffer first.

		bytes = decoder->outbuf_len - decoder->outbuf_pos;

		if (buf_len - filled < bytes) {
			bytes = buf_len - filled;
		}

		lhasa_bytes_copy(buf + filled, decoder->outbuf + decoder->outbuf_pos,
		                 bytes);
		decoder->outbuf_pos += bytes;
		filled += bytes;

		// If we previously encountered a failure reading from
		// the decoder, don't try to call the read function again.

		if (decoder->decoder_failed) {
			break;
		}

		// If outbuf is now empty, we can process another run to
		// re-fill it.

		if (decoder->outbuf_pos >= decoder->outbuf_len) {
			decoder->outbuf_len
			    = decoder->dtype->read(decoder + 1,
			                           decoder->outbuf);
			decoder->outbuf_pos = 0;
		}

		// No more data to be read?

		if (decoder->outbuf_len == 0) {
			decoder->decoder_failed = 1;
			break;
		}
	}

	// Update CRC.

	lha_crc16_buf(&decoder->crc, buf, filled);

	// Track stream position.

	decoder->stream_pos += filled;

	// Check progress callback, if one is set:

	if (decoder->progress_callback != NULL) {
		check_progress_callback(decoder);
	}

	return filled;
}

uint16_t lha_decoder_get_crc(LHADecoder *decoder)
{
	return decoder->crc;
}

#undef lha_decoder_get_length

// This is the old version of lha_decoder_get_length, retained for ABI
// compatibility purposes.
size_t lha_decoder_get_length(LHADecoder *decoder)
{
	if (decoder->stream_pos > SIZE_MAX) {
		return SIZE_MAX;
	}
	return decoder->stream_pos;
}

// The "actual" lha_decoder_get_length; code gets #define-renamed to use this.
uint64_t lha_decoder_get_length64(LHADecoder *decoder)
{
	return decoder->stream_pos;
}
