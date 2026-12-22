PROG = web_page
SRCS = main.c
PKGS = axparameter glib-2.0 jansson

CFLAGS += -I/opt/civetweb/include -Wall -Wextra -Werror $(shell pkg-config --cflags $(PKGS))
LDLIBS += /opt/civetweb/libcivetweb.a -lpthread $(shell pkg-config --libs $(PKGS))

all: $(PROG)

$(PROG): $(SRCS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

clean:
	rm -f $(PROG) *.eap *LICENSE.txt
