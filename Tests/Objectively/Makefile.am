
AM_TESTS_ENVIRONMENT = \
	AM_TESTS=1; export AM_TESTS;

DEFAULT_INCLUDES = \
	$(top_srcdir)/Sources

TESTS = \
	Array \
	Boole \
	Data \
	Date \
	Dictionary \
	HashTable \
	IndexPath \
	IndexSet \
	JSON \
	List \
	Log \
	Null \
	Number \
	Object \
	OperationQueue \
	PointerArray \
	Process \
	Regexp \
	Resource \
	Set \
	String \
	StringReader \
	Stream \
	Thread \
	ThreadPool \
	URLCache \
	URL \
	URLSession \
	Vector

XFAIL_TESTS = \
	RESTClient

CFLAGS += \
	-I$(top_srcdir)/Sources \
	@HOST_CFLAGS@ \
	@CHECK_CFLAGS@

LDADD = \
	$(top_srcdir)/Sources/Objectively/libObjectively.la \
	@HOST_LIBS@ \
	@CHECK_LIBS@

check_PROGRAMS = \
	$(TESTS) \
	RESTClient
