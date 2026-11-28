/*
ranked_sig.h - cstest: signature of the ranked match history (header only)

Each line of ranked/history.txt is signed with HMAC-SHA256 and a key built
into client.dll and menu.dll (identical copies: cs16 cl_dll/ranked_sig.h, mainui menus/RankedSig.h, tools/steam-broker/ranked_sig.h).
Lines also carry a sequence number and the ELO before/after the match, which
must follow each other: editing, inserting or reordering lines invalidates the
history from that point. Deleting the most recent lines (rollback) is not
detected locally; only a ranking server can make the rating fully trustworthy.
*/
#ifndef RANKED_SIG_H
#define RANKED_SIG_H

#include <stdint.h>
#include <string.h>
#include <stdio.h>

typedef struct { uint32_t h[8]; uint64_t len; uint8_t buf[64]; size_t n; } rsig_sha256_t;

static const uint32_t rsig_k[64] = {
	0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
	0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
	0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
	0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
	0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
	0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
	0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
	0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };

#define RSIG_ROR( x, n ) ((( x ) >> ( n )) | (( x ) << ( 32 - ( n ))))

static void rsig_block( rsig_sha256_t *c, const uint8_t *p )
{
	uint32_t w[64], a, b, d, e, f, g, h, cc, t1, t2;
	for( int i = 0; i < 16; i++ )
		w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
	for( int i = 16; i < 64; i++ )
	{
		uint32_t s0 = RSIG_ROR( w[i - 15], 7 ) ^ RSIG_ROR( w[i - 15], 18 ) ^ ( w[i - 15] >> 3 );
		uint32_t s1 = RSIG_ROR( w[i - 2], 17 ) ^ RSIG_ROR( w[i - 2], 19 ) ^ ( w[i - 2] >> 10 );
		w[i] = w[i - 16] + s0 + w[i - 7] + s1;
	}
	a = c->h[0]; b = c->h[1]; cc = c->h[2]; d = c->h[3]; e = c->h[4]; f = c->h[5]; g = c->h[6]; h = c->h[7];
	for( int i = 0; i < 64; i++ )
	{
		t1 = h + ( RSIG_ROR( e, 6 ) ^ RSIG_ROR( e, 11 ) ^ RSIG_ROR( e, 25 )) + (( e & f ) ^ ( ~e & g )) + rsig_k[i] + w[i];
		t2 = ( RSIG_ROR( a, 2 ) ^ RSIG_ROR( a, 13 ) ^ RSIG_ROR( a, 22 )) + (( a & b ) ^ ( a & cc ) ^ ( b & cc ));
		h = g; g = f; f = e; e = d + t1; d = cc; cc = b; b = a; a = t1 + t2;
	}
	c->h[0] += a; c->h[1] += b; c->h[2] += cc; c->h[3] += d; c->h[4] += e; c->h[5] += f; c->h[6] += g; c->h[7] += h;
}

static void rsig_init( rsig_sha256_t *c )
{
	static const uint32_t iv[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 };
	memcpy( c->h, iv, sizeof( iv ));
	c->len = 0;
	c->n = 0;
}

static void rsig_update( rsig_sha256_t *c, const void *data, size_t len )
{
	const uint8_t *p = (const uint8_t *)data;
	c->len += len;
	while( len-- )
	{
		c->buf[c->n++] = *p++;
		if( c->n == 64 )
		{
			rsig_block( c, c->buf );
			c->n = 0;
		}
	}
}

static void rsig_final( rsig_sha256_t *c, uint8_t out[32] )
{
	uint64_t bits = c->len * 8;
	uint8_t pad = 0x80, zero = 0, lenb[8];
	rsig_update( c, &pad, 1 );
	while( c->n != 56 )
		rsig_update( c, &zero, 1 );
	for( int i = 0; i < 8; i++ )
		lenb[i] = (uint8_t)( bits >> ( 56 - 8 * i ));
	rsig_update( c, lenb, 8 );
	for( int i = 0; i < 8; i++ )
	{
		out[i * 4] = (uint8_t)( c->h[i] >> 24 ); out[i * 4 + 1] = (uint8_t)( c->h[i] >> 16 );
		out[i * 4 + 2] = (uint8_t)( c->h[i] >> 8 ); out[i * 4 + 3] = (uint8_t)c->h[i];
	}
}

// the key is never stored in clear: it is rebuilt from scattered constants
static void rsig_key( uint8_t key[32] )
{
	static const uint32_t a[8] = { 0x11111111, 0x22222222, 0x33333333, 0x44444444, 0x55555555, 0x66666666, 0x77777777, 0x88888888 }; /* PUBLIC PLACEHOLDER: the real key is private (not in this repository) */
	static const uint32_t b[8] = { 0x01010101, 0x02020202, 0x03030303, 0x04040404, 0x05050505, 0x06060606, 0x07070707, 0x08080808 }; /* PUBLIC PLACEHOLDER */
	for( int i = 0; i < 8; i++ )
	{
		uint32_t v = ( a[i] ^ RSIG_ROR( b[i], ( i * 5 + 3 ) & 31 )) + 0x9E3779B9u * ( i + 1 );
		key[i * 4] = (uint8_t)( v >> 24 ); key[i * 4 + 1] = (uint8_t)( v >> 16 );
		key[i * 4 + 2] = (uint8_t)( v >> 8 ); key[i * 4 + 3] = (uint8_t)v;
	}
}

// hex of the first 16 bytes of HMAC-SHA256(key, msg), 33 chars with the terminator
static void rsig_sign( const char *msg, size_t len, char out[33] )
{
	uint8_t key[32], ipad[64], opad[64], inner[32], mac[32];
	rsig_sha256_t c;

	rsig_key( key );
	memset( ipad, 0x36, 64 );
	memset( opad, 0x5c, 64 );
	for( int i = 0; i < 32; i++ )
	{
		ipad[i] ^= key[i];
		opad[i] ^= key[i];
	}
	rsig_init( &c ); rsig_update( &c, ipad, 64 ); rsig_update( &c, msg, len ); rsig_final( &c, inner );
	rsig_init( &c ); rsig_update( &c, opad, 64 ); rsig_update( &c, inner, 32 ); rsig_final( &c, mac );
	for( int i = 0; i < 16; i++ )
		snprintf( out + i * 2, 3, "%02x", mac[i] );
	memset( key, 0, sizeof( key ));
}

// line = "v2|...|<sig>": true if the signature matches the rest of the line
static int rsig_check( const char *line )
{
	const char *bar = strrchr( line, '|' );
	char sig[33];
	if( !bar || strncmp( line, "v2|", 3 ) || strlen( bar + 1 ) < 32 )
		return 0;
	rsig_sign( line, (size_t)( bar - line ), sig );
	return !strncmp( sig, bar + 1, 32 );
}

#endif // RANKED_SIG_H
