PROG = web_fcgi
SRCS = main.c
PKGS = axparameter fcgi glib-2.0 jansson

# No -Werror here, so it builds while TODOs are still open.
CFLAGS += -Wall -Wextra $(shell pkg-config --cflags $(PKGS))
LDLIBS += $(shell pkg-config --libs $(PKGS))

all: $(PROG)

$(PROG): $(SRCS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

clean:
	rm -f $(PROG) *.eap *LICENSE.txt
