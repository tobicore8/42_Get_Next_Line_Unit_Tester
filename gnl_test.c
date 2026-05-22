#include "get_next_line.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>

/* ************************************************************************** */
/*  Compile:                                                                  */
/*    cc -Wall -Wextra -Werror -D BUFFER_SIZE=<n>                             */
/*       get_next_line.c get_next_line_utils.c gnl_test.c -o gnl_test         */
/*                                                                            */
/*  Mit AddressSanitizer (empfohlen):                                         */
/*    cc -Wall -Wextra -Werror -D BUFFER_SIZE=<n> -fsanitize=address,undefined*/
/*       get_next_line.c get_next_line_utils.c gnl_test.c -o gnl_test         */
/*                                                                            */
/*  Interessante BUFFER_SIZE Werte zum Testen: 1, 3, 5, 42, 9999, 10000000   */
/* ************************************************************************** */

static int	g_passed = 0;
static int	g_failed = 0;

static void	check(const char *test_name, char *got, const char *expected)
{
	if (!got && !expected)
	{
		printf("  [PASS] %s → NULL\n", test_name);
		g_passed++;
		return ;
	}
	if (got && expected && strcmp(got, expected) == 0)
	{
		printf("  [PASS] %s → \"%s\"\n", test_name, got);
		g_passed++;
		free(got);
		return ;
	}
	printf("  [FAIL] %s\n", test_name);
	printf("         expected: \"%s\"\n", expected ? expected : "NULL");
	printf("         got:      \"%s\"\n", got ? got : "NULL");
	g_failed++;
	if (got)
		free(got);
}

/* ── Helper: Datei anlegen ─────────────────────────────────────────────── */

static int	make_file(const char *path, const char *content, int len)
{
	int	fd;

	fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (fd < 0)
		return (-1);
	write(fd, content, len);
	close(fd);
	return (0);
}

/* ── TEST 1: Normale Datei mit mehreren Zeilen ─────────────────────────── */

static void	test_normal(void)
{
	int		fd;

	printf("\n=== TEST 1: Normale Datei ===\n");
	make_file("/tmp/gnl_normal.txt", "line1\nline2\nline3\n", 18);
	fd = open("/tmp/gnl_normal.txt", O_RDONLY);
	check("line 1", get_next_line(fd), "line1\n");
	check("line 2", get_next_line(fd), "line2\n");
	check("line 3", get_next_line(fd), "line3\n");
	check("EOF",    get_next_line(fd), NULL);
	check("EOF x2", get_next_line(fd), NULL);
	close(fd);
}

/* ── TEST 2: Kein \n am Ende ────────────────────────────────────────────── */

static void	test_no_newline_at_eof(void)
{
	int		fd;

	printf("\n=== TEST 2: Kein \\n am Ende ===\n");
	make_file("/tmp/gnl_nonl.txt", "hello", 5);
	fd = open("/tmp/gnl_nonl.txt", O_RDONLY);
	check("last line without \\n", get_next_line(fd), "hello");
	check("EOF", get_next_line(fd), NULL);
	close(fd);

	make_file("/tmp/gnl_nonl2.txt", "first\nsecond", 12);
	fd = open("/tmp/gnl_nonl2.txt", O_RDONLY);
	check("line 1 (has \\n)",          get_next_line(fd), "first\n");
	check("line 2 (no \\n at EOF)",    get_next_line(fd), "second");
	check("EOF",                        get_next_line(fd), NULL);
	close(fd);
}

/* ── TEST 3: Leere Datei ────────────────────────────────────────────────── */

static void	test_empty_file(void)
{
	int	fd;

	printf("\n=== TEST 3: Leere Datei ===\n");
	make_file("/tmp/gnl_empty.txt", "", 0);
	fd = open("/tmp/gnl_empty.txt", O_RDONLY);
	check("empty file → NULL", get_next_line(fd), NULL);
	close(fd);
}

/* ── TEST 4: Nur ein \n ─────────────────────────────────────────────────── */

static void	test_only_newline(void)
{
	int	fd;

	printf("\n=== TEST 4: Nur ein \\n ===\n");
	make_file("/tmp/gnl_nl.txt", "\n", 1);
	fd = open("/tmp/gnl_nl.txt", O_RDONLY);
	check("single \\n line", get_next_line(fd), "\n");
	check("EOF",             get_next_line(fd), NULL);
	close(fd);
}

/* ── TEST 5: Mehrere \n hintereinander (Leerzeilen) ────────────────────── */

static void	test_empty_lines(void)
{
	int	fd;

	printf("\n=== TEST 5: Leerzeilen ===\n");
	make_file("/tmp/gnl_emptylines.txt", "\n\n\nA\n", 5);
	fd = open("/tmp/gnl_emptylines.txt", O_RDONLY);
	check("empty line 1", get_next_line(fd), "\n");
	check("empty line 2", get_next_line(fd), "\n");
	check("empty line 3", get_next_line(fd), "\n");
	check("line A",       get_next_line(fd), "A\n");
	check("EOF",          get_next_line(fd), NULL);
	close(fd);
}

/* ── TEST 6: Ungültiger fd ──────────────────────────────────────────────── */

static void	test_invalid_fd(void)
{
	printf("\n=== TEST 6: Ungültiger fd ===\n");
	check("fd = -1",  get_next_line(-1),  NULL);
	check("fd = 999", get_next_line(999), NULL);
}

/* ── TEST 7: DER KRITISCHE BUG                                              */
/*   Zwei \n in einem einzigen read()-Chunk.                                 */
/*   Mit BUFFER_SIZE=5 und "AB\nC\nDEFGH":                                   */
/*   Read 1 liefert "AB\nC\n" (2x \n).                                       */
/*   post_nl = "C\n" → wird in buf gespeichert (buf enthält jetzt \n!).      */
/*   Read 2 liefert "DEFGH", ft_strchr findet \n aus altem buf sofort.       */
/*   post_nl = "DEFGH" (5 Zeichen) → copy schreibt buf[5] → OVERFLOW.       */

static void	test_two_newlines_in_one_read(void)
{
	int		fd;

	printf("\n=== TEST 7: Kritischer Bug – zwei \\n in einem Read-Chunk ===\n");
	printf("    (BUFFER_SIZE=%d)\n", BUFFER_SIZE);
	/*
	** "AB\nC\nDEFGH" — 10 Bytes.
	** Mit BUFFER_SIZE=5: erster read() = "AB\nC\n" → zwei \n im Chunk.
	** Mit BUFFER_SIZE=3: erster read() = "AB\n" → ein \n → kein Bug.
	**                    zweiter read() = "C\n" → ein \n → kein Bug.
	**                    Aber mit BUFFER_SIZE=5 tritt er auf!
	*/
	make_file("/tmp/gnl_bug.txt", "AB\nC\nDEFGH", 10);
	fd = open("/tmp/gnl_bug.txt", O_RDONLY);
	check("line 1", get_next_line(fd), "AB\n");
	check("line 2", get_next_line(fd), "C\n");
	check("line 3 (no \\n)", get_next_line(fd), "DEFGH");
	check("EOF",   get_next_line(fd), NULL);
	close(fd);
}

/* ── TEST 8: Sehr lange Zeile (länger als BUFFER_SIZE) ─────────────────── */

static void	test_long_line(void)
{
	int		fd;
	char	long_line[1001];
	char	expected[1002];

	printf("\n=== TEST 8: Sehr lange Zeile ===\n");
	memset(long_line, 'A', 1000);
	long_line[1000] = '\0';
	memset(expected, 'A', 1000);
	expected[1000] = '\n';
	expected[1001] = '\0';

	fd = open("/tmp/gnl_long.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
	write(fd, long_line, 1000);
	write(fd, "\n", 1);
	write(fd, "short\n", 6);
	close(fd);

	fd = open("/tmp/gnl_long.txt", O_RDONLY);
	check("1000-char line", get_next_line(fd), expected);
	check("short line",     get_next_line(fd), "short\n");
	check("EOF",            get_next_line(fd), NULL);
	close(fd);
}

/* ── TEST 9: stdin (manuell, wird übersprungen wenn nicht interaktiv) ───── */

static void	test_stdin_note(void)
{
	printf("\n=== TEST 9: stdin ===\n");
	printf("  [INFO] stdin-Test muss manuell durchgefuehrt werden:\n");
	printf("         echo 'hello' | ./gnl_test\n");
	printf("         Oder: ./gnl_test  dann Text eingeben, Enter, Ctrl+D\n");
}

/* ── TEST 10: Datei mit exakt BUFFER_SIZE Zeichen vor \n ───────────────── */

static void	test_exactly_buffer_size(void)
{
	int		fd;
	char	content[64];
	char	expected[65];
	int		i;

	printf("\n=== TEST 10: Genau BUFFER_SIZE Zeichen vor \\n ===\n");
	printf("    (BUFFER_SIZE=%d)\n", BUFFER_SIZE);
	if (BUFFER_SIZE > 60)
	{
		printf("  [SKIP] BUFFER_SIZE zu gross fuer diesen Test\n");
		return ;
	}
	i = 0;
	while (i < BUFFER_SIZE)
	{
		content[i] = 'X';
		expected[i] = 'X';
		i++;
	}
	content[BUFFER_SIZE] = '\n';
	content[BUFFER_SIZE + 1] = '\0';
	expected[BUFFER_SIZE] = '\n';
	expected[BUFFER_SIZE + 1] = '\0';

	make_file("/tmp/gnl_exact.txt", content, BUFFER_SIZE + 1);
	fd = open("/tmp/gnl_exact.txt", O_RDONLY);
	check("line = exactly BUFFER_SIZE chars + \\n", get_next_line(fd), expected);
	check("EOF", get_next_line(fd), NULL);
	close(fd);
}

/* ── TEST 11: Viele kurze Zeilen ────────────────────────────────────────── */

static void	test_many_short_lines(void)
{
	int		fd;
	char	*line;
	int		count;

	printf("\n=== TEST 11: Viele kurze Zeilen ===\n");
	fd = open("/tmp/gnl_many.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
	count = 0;
	while (count < 100)
	{
		write(fd, "x\n", 2);
		count++;
	}
	close(fd);

	fd = open("/tmp/gnl_many.txt", O_RDONLY);
	count = 0;
	line = get_next_line(fd);
	while (line)
	{
		if (strcmp(line, "x\n") != 0)
		{
			printf("  [FAIL] line %d: expected 'x\\n', got '%s'\n",
				count + 1, line);
			g_failed++;
			free(line);
			close(fd);
			return ;
		}
		free(line);
		count++;
		line = get_next_line(fd);
	}
	if (count == 100)
	{
		printf("  [PASS] 100 Zeilen korrekt gelesen\n");
		g_passed++;
	}
	else
	{
		printf("  [FAIL] erwartet 100 Zeilen, gelesen: %d\n", count);
		g_failed++;
	}
	close(fd);
}

/* ── ERGEBNIS ───────────────────────────────────────────────────────────── */

int	main(void)
{
	printf("╔══════════════════════════════════════╗\n");
	printf("║  get_next_line Testsuite             ║\n");
	printf("║  BUFFER_SIZE = %-5d                 ║\n", BUFFER_SIZE);
	printf("╚══════════════════════════════════════╝\n");

	test_normal();
	test_no_newline_at_eof();
	test_empty_file();
	test_only_newline();
	test_empty_lines();
	test_invalid_fd();
	test_two_newlines_in_one_read();
	test_long_line();
	test_stdin_note();
	test_exactly_buffer_size();
	test_many_short_lines();

	printf("\n══════════════════════════════════════\n");
	printf("  Ergebnis: %d/%d bestanden\n",
		g_passed, g_passed + g_failed);
	if (g_failed == 0)
		printf("  Alle Tests bestanden!\n");
	else
		printf("  %d Tests FEHLGESCHLAGEN\n", g_failed);
	printf("══════════════════════════════════════\n");
	return (g_failed > 0 ? 1 : 0);
}
