/* Copyright 2026, Dario Casalinuovo. All rights reserved. */
/* Collect .text/.rodata/.data/.bss input sections from the objects and
 * archives in argv, shuffle them with the keyed PRNG and write the
 * ordering file in the linker's syntax. ELF64 LE parsed directly. */
#include "seed.h"
#include "prng.h"
#include "order.h"

#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define XK_TEXT 0
#define XK_RODATA 1
#define XK_DATA 2
#define XK_BSS 3
#define XK_COUNT 4

static const char *const kind_out[XK_COUNT] = {
	".text", ".rodata", ".data", ".bss"
};

struct names {
	char **v;
	size_t n, cap;
};

static int names_push(struct names *nb, const char *s)
{
	if (nb->n == nb->cap) {
		size_t cap = nb->cap ? nb->cap * 2 : 16;
		char **v = realloc(nb->v, cap * sizeof(*v));
		if (!v)
			return -1;
		nb->v = v;
		nb->cap = cap;
	}
	char *dup = strdup(s);
	if (!dup)
		return -1;
	nb->v[nb->n++] = dup;
	return 0;
}

static void names_free(struct names *nb)
{
	for (size_t i = 0; i < nb->n; i++)
		free(nb->v[i]);
	free(nb->v);
	nb->v = NULL;
	nb->n = nb->cap = 0;
}

/* -1, or XK_* the section belongs to */
static int kind_of(const char *name)
{
	static const char *const kind_in[XK_COUNT] = {
		".text", ".rodata", ".data", ".bss"
	};
	for (int k = 0; k < XK_COUNT; k++) {
		size_t len = strlen(kind_in[k]);
		if (strncmp(name, kind_in[k], len) == 0
				&& (name[len] == '\0' || name[len] == '.'))
			return k;
	}
	return -1;
}

/* the NAME part of .text.NAME, NULL for the bare section */
static const char *text_name(const char *name)
{
	static const char prefix[] = ".text.";
	size_t len = sizeof(prefix) - 1;
	if (strncmp(name, prefix, len) == 0)
		return name + len;
	return NULL;
}

static void elf_collect(struct names *nb, const unsigned char *buf, size_t len)
{
	if (len < sizeof(Elf64_Ehdr))
		return;
	Elf64_Ehdr eh;
	memcpy(&eh, buf, sizeof(eh));
	if (memcmp(eh.e_ident, ELFMAG, SELFMAG) != 0
			|| eh.e_ident[EI_CLASS] != ELFCLASS64
			|| eh.e_ident[EI_DATA] != ELFDATA2LSB)
		return;
	if (eh.e_shoff == 0 || eh.e_shnum == 0
			|| eh.e_shstrndx >= eh.e_shnum
			|| eh.e_shoff > len
			|| eh.e_shnum > (len - eh.e_shoff) / sizeof(Elf64_Shdr))
		return;
	Elf64_Shdr strsh;
	memcpy(&strsh, buf + eh.e_shoff + eh.e_shstrndx * sizeof(Elf64_Shdr),
		sizeof(strsh));
	if (strsh.sh_offset > len || strsh.sh_size > len - strsh.sh_offset)
		return;
	const char *strs = (const char *)buf + strsh.sh_offset;
	for (size_t i = 1; i < eh.e_shnum; i++) {
		Elf64_Shdr sh;
		memcpy(&sh, buf + eh.e_shoff + i * sizeof(Elf64_Shdr), sizeof(sh));
		if (sh.sh_type == SHT_NULL || sh.sh_name >= strsh.sh_size)
			continue;
		const char *name = strs + sh.sh_name;
		int k = kind_of(name);
		if (k >= 0 && names_push(&nb[k], name) < 0)
			return;
	}
}

/* walk an ar archive; parse every ELF member with elf_collect */
static void ar_collect(struct names *nb, const unsigned char *buf, size_t len)
{
	size_t off = 8;		/* "!<arch>\n" */
	const char *table = NULL;
	size_t tablelen = 0;
	while (off + 60 <= len) {
		const unsigned char *h = buf + off;
		if (memcmp(h + 58, "`\n", 2) != 0)
			return;		/* not an archive */
		char nsize[11];
		memcpy(nsize, h + 48, 10);
		nsize[10] = '\0';
		size_t size = (size_t)strtoul(nsize, NULL, 10);
		size_t data = off + 60;
		if (data + size > len)
			return;
		char name[17];
		memcpy(name, h, 16);
		name[16] = '\0';
		char *sp = strchr(name, ' ');
		if (sp)
			*sp = '\0';
		if (strcmp(name, "/") == 0 || strcmp(name, "__.SYMDEF") == 0
				|| memcmp(name, "__.SYMDEF", 9) == 0) {
			off = data + size + (size & 1);
			continue;
		}
		if (strcmp(name, "//") == 0) {	/* GNU long-name table */
			table = (const char *)buf + data;
			tablelen = size;
			off = data + size + (size & 1);
			continue;
		}
		char path[4096];
		if (name[0] == '/') {	/* "/N": offset in the long-name table */
			size_t o = (size_t)strtoul(name + 1, NULL, 10);
			if (!table || o >= tablelen) {
				off = data + size + (size & 1);
				continue;
			}
			size_t nl = strnlen(table + o, tablelen - o);
			memcpy(path, table + o, nl < sizeof(path) ? nl : sizeof(path) - 1);
			path[nl < sizeof(path) ? nl : sizeof(path) - 1] = '\0';
			char *slash = strrchr(path, '/');
			if (slash)	/* "name/" kept the trailing slash */
				*slash = '\0';
		} else {
			/* short name, GNU style ends with '/' */
			size_t nl = strlen(name);
			if (nl > 0 && name[nl - 1] == '/')
				name[nl - 1] = '\0';
			snprintf(path, sizeof(path), "%s", name);
		}
		if (size >= SELFMAG
				&& memcmp(buf + data, ELFMAG, SELFMAG) == 0)
			elf_collect(nb, buf + data, size);
		off = data + size + (size & 1);
	}
}

static void file_collect(struct names *nb, const char *path)
{
	int fd = open(path, O_RDONLY);
	if (fd < 0)
		return;		/* skip silently */
	struct stat st;
	if (fstat(fd, &st) < 0 || st.st_size == 0
			|| st.st_size > (off_t)(64u << 20)) {
		close(fd);
		return;
	}
	size_t len = (size_t)st.st_size;
	unsigned char *buf = malloc(len);
	if (!buf) {
		close(fd);
		return;
	}
	size_t got = 0;
	while (got < len) {
		ssize_t n = read(fd, buf + got, len - got);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (n == 0)
			break;
		got += (size_t)n;
	}
	close(fd);
	if (got >= 8 && memcmp(buf, "!<arch>\n", 8) == 0)
		ar_collect(nb, buf, got);
	else
		elf_collect(nb, buf, got);
	explicit_bzero(buf, len);
	free(buf);
}

static void shuffle(struct xdl_prng *p, struct names *nb)
{
	if (!p)
		return;
	for (size_t i = nb->n; i > 1; i--) {
		size_t j = (size_t)xdl_prng_below(p, (uint64_t)i);
		char *t = nb->v[i - 1];
		nb->v[i - 1] = nb->v[j];
		nb->v[j] = t;
	}
}

int xdl_write_order(enum xdl_linker ld, char *const argv[],
		struct xdl_prng *p, int fd)
{
	if (ld != XDLINKER_LD_BFD && ld != XDLINKER_LD_LLD)
		return -EINVAL;
	struct names nb[XK_COUNT] = { { 0 } };
	for (char *const *a = argv; *a; a++) {
		if ((*a)[0] == '-')
			continue;
		file_collect(nb, *a);
	}
	for (int k = 0; k < XK_COUNT; k++)
		shuffle(p, &nb[k]);
	int err = 0;
	if (ld == XDLINKER_LD_BFD) {
		for (int k = 0; k < XK_COUNT && !err; k++) {
			if (dprintf(fd, "%s : {", kind_out[k]) < 0)
				err = -errno;
			for (size_t i = 0; i < nb[k].n && !err; i++)
				if (dprintf(fd, " *(%s)", nb[k].v[i]) < 0)
					err = -errno;
			if (!err && dprintf(fd, " }\n") < 0)
				err = -errno;
		}
	} else {
		/* --symbol-ordering-file: the NAME part of .text.NAME, per line */
		for (size_t i = 0; i < nb[XK_TEXT].n && !err; i++) {
			const char *name = text_name(nb[XK_TEXT].v[i]);
			if (name && dprintf(fd, "%s\n", name) < 0)
				err = -errno;
		}
	}
	for (int k = 0; k < XK_COUNT; k++)
		names_free(&nb[k]);
	return err;
}
