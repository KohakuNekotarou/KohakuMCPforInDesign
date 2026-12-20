//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - the Python half of KIDMCPPython: what the interpreter runs once, right after it started
//  (2026-11-13). Included by KIDMCPPython.cpp only.
//
//  It runs in a module of its own ("_kidmcp_host"), with _folder set to the CPython folder. What it leaves there:
//    _run(source, label, path, fresh, given, as_text)   runs a script (str, or a file's bytes) and returns
//                                       (has value, value, value cut, printed, printed cut, traceback, line, the line's text,
//                                        the value was None, what the runner itself says of the run - whole lines, or '')
//    _quiet                             a set a module of the host's adds its file's name to ("<indesign>"): its frames are
//                                       then left out of a script's traceback (its lines are not the script's author's)
//    _helps                             a list a module of the host's adds a function to: help(thing, ...) asks each in
//                                       turn for its words on the thing (None: not mine), before Python's own help
//    _hints                             (2026-12-16) a list a module of the host's adds a function to: asked of an error a
//                                       run raised, its words ('' or a line) go after the traceback - _hinted
//    _begin                             None, or the function a module of the host's left here: called at each run's start
//                                       with given - what the host handed the run, a tuple of (name, value) - and the dict
//                                       of the names the script runs among, before the script's first statement; what it
//                                       raises is the run's error
//    _gave                              None, or the function a module of the host's left here for the run at work: called
//                                       with the value of the script's last expression when that is not None - for a host
//                                       that hands the value on as a value, not as its repr(); what it raises is let go
//                                       (the repr() stands)
//    _call(module, function, values, nested)   calls a function of one of the host's own modules with what the host
//                                       hands it (a function a script gave InDesign, called back) and returns _run's report;
//                                       nested: inside a script's run - what it prints is the run's, a stop goes on to it
//    _rest()                            when _run itself was thrown out of: settles, and returns (printed, printed cut)
//    _shutdown()                        at the process's end
//    _install(name, source)             makes a module of the host's own, importable by that name
//  (the functions KIDMCPPython::Provide gives scripts are put there too, by their names) - and what it changes for every
//  script:
//    sys.modules               this module and the installed ones are in it at each run's start, whatever a script did
//    sys.stdout / sys.stderr   one sink, read after each run (a GUI process has none: they are None, and print() is lost)
//    sys.stdin                 at its end at once (nobody can type): input() raises EOFError
//    sys.executable            the carried python.exe - not the hosting program, which multiprocessing would start again
//    sys.argv                  [''] (the script's path while a file runs)
//    help                      there (no site module puts it): Python's own, written to the run's output and never paged
//    time.sleep                sleeps in slices of 50 ms, so that a request to stop is taken during a long sleep
//    import                    a module read from a script's own file is read again once that file has changed (_reread:
//                              importlib.machinery.SourceFileLoader.path_stats notes each such file as it is read, and
//                              sys.meta_path ends with _Again, which finds a forgotten module where it was)
//
//  Pure ASCII, and in two pieces: one string literal of the compiler's holds 16 KB.
//
//========================================================================================
#ifndef __KIDMCPPythonBootstrap_h__
#define __KIDMCPPythonBootstrap_h__

namespace KIDMCPPython
{
	// The name the code below is compiled under (what a traceback of its own would call it).
	static const char* const kHostFile = "<kidmcp host>";

	static const char* const kBootstrap = R"KIDMCP(
import sys, io, os, ast, time, types, builtins, linecache, traceback, weakref
import importlib.machinery, importlib.util

_LIMIT = 1000000

class _Sink(io.TextIOBase):
    # What scripts write, kept for whoever ran them - up to _LIMIT characters a run.
    encoding = 'utf-8'
    errors = 'backslashreplace'
    def __init__(self):
        self._parts = []
        self._size = 0
        self._cut = False
    def writable(self):
        return True
    def close(self):
        pass    # the one sink of every run: a script that closes it does not close it for the next
    def write(self, text):
        if not isinstance(text, str):
            raise TypeError('write() argument must be str, not ' + type(text).__name__)
        room = _LIMIT - self._size
        kept = text
        if len(text) > room:
            kept = text[:room]
            self._cut = True
        if kept:
            self._parts.append(kept)
            self._size += len(kept)
        return len(text)
    def take(self):
        taken = (''.join(self._parts), self._cut)
        self._parts = []
        self._size = 0
        self._cut = False
        return taken

class _NoInput(io.TextIOBase):
    # Nobody is there to type: every read finds the end.
    encoding = 'utf-8'
    def readable(self):
        return True
    def close(self):
        pass
    def read(self, size=-1):
        return ''
    def readline(self, size=-1):
        return ''

_sink = _Sink()
_input = _NoInput()

def _streams():
    sys.stdout = sys.stderr = sys.__stdout__ = sys.__stderr__ = _sink
    sys.stdin = sys.__stdin__ = _input

_streams()
sys.argv = ['']
sys.executable = _folder + '\\python.exe'
if hasattr(sys, '_base_executable'):
    sys._base_executable = sys.executable

_real_sleep = time.sleep

def _sleep(seconds):
    # Whole in slices of 50 ms, so that a request to stop is taken between two. What the real one refuses - no number,
    # below zero, not a number, without end - is left to it to refuse.
    try:
        sliced = 0.05 < seconds < float('inf')
    except TypeError:
        sliced = False
    if not sliced:
        return _real_sleep(seconds)
    end = time.monotonic() + seconds
    while True:
        left = end - time.monotonic()
        if left <= 0:
            return None
        _real_sleep(left if left < 0.05 else 0.05)

_sleep.__name__ = _sleep.__qualname__ = 'sleep'
_sleep.__doc__ = _real_sleep.__doc__
time.sleep = _sleep

_main = sys.modules['__main__']    # the module whose names the runs that are not fresh share
_lent = None                       # the folder a file's run put at the head of sys.path
_labels = []                       # the scripts given as text whose lines linecache holds (the newest 64)
_modules = {__name__: sys.modules[__name__]}    # this module and the host's own (_install), by the names they are imported by
_begin = None                      # what a module of the host's wants called at each run's start, with what the host handed the run
_gave = None                       # ... and with the value of a run's last expression (set by that module for the run at work)
_quiet = set()                     # the files, as a traceback names them, whose frames a script's traceback leaves out
_helps = []                        # what the host's modules say of their own things: help(thing, ...) asks each in turn
_hints = []                        # (2026-12-16) what they add to an error's words: each asked of the error, '' or a line

class _Help:
    # help(thing): a module of the host's is asked first; Python's own help says the rest - written to the run's
    # output, never paged. Alone it would wait for somebody to type: it says what it is.
    def __repr__(self):
        return 'help(thing) says what a thing is and has.'
    def __call__(self, *args, **kwargs):
        if not args and not kwargs:
            print(repr(self))
            return None
        for tell in _helps:
            try:
                text = tell(*args, **kwargs)
            except TypeError:
                text = None
            if text is not None:
                print(text)
                return None
        import pydoc
        return pydoc.Helper(output=sys.stdout)(*args, **kwargs)

builtins.help = _Help()

def _install(name, source):
    # A module of the host's own, made from its source. Its lines are linecache's for good: a traceback through it shows them.
    label = '<' + name + '>'
    module = types.ModuleType(name)
    exec(compile(source, label, 'exec'), module.__dict__)
    linecache.cache[label] = (len(source), None, source.splitlines(True), label)
    _modules[name] = module
    sys.modules[name] = module

_HERE = _install.__code__.co_filename    # this file, as a traceback names it
)KIDMCP"
R"KIDMCP(
# ---- a module of a script's own whose file changed since its import is read again (2026-11-15) ----
# Python imports a module once. A file of a script's own - a helper beside it - saved again by its author stayed its
# first version for the rest of the session, and the version just corrected was not the one that ran. So before each
# run, when a file such a module was read from is not what it was, every module read from the scripts' own files is
# forgotten: the run's imports read them as they are now. All of them - one that did not change may have taken a value
# from one that did - but not a module whose file is gone (nothing to read it from again), and not a package with a
# compiled part (Python loads such a part once). The run's report says what was forgotten (_run's last item).
# A script's own file: a .py that is not this Python's and not an installed library's (a site-packages folder).
_HOME = os.path.normcase(_folder) + os.sep
_own = {}                   # (module name, file): the file as it was when the module was read from it (_state)
_old = weakref.WeakSet()    # the modules forgotten since, each for as long as something still holds it
_where = {}                 # a forgotten module's name: its file - where an import finds it again (_Again)

def _state(file):
    # A file as it is: (time written, size, None) - or, written within the last 2 s, its bytes' hash for the None: two
    # versions written that close together can carry the same time and size, so such a one is told by what it holds.
    try:
        at = os.stat(file)
        if time.time_ns() - at.st_mtime_ns >= 2000000000:
            return (at.st_mtime_ns, at.st_size, None)
        with open(file, 'rb') as source:
            return (at.st_mtime_ns, at.st_size, hash(source.read()))
    except OSError:
        return None

def _changed(file, was):
    try:
        at = os.stat(file)
        if (at.st_mtime_ns, at.st_size) != was[:2]:
            return True
        if was[2] is None:
            return False
        with open(file, 'rb') as source:
            return hash(source.read()) != was[2]
    except OSError:
        return False

_real_stats = importlib.machinery.SourceFileLoader.path_stats

def _path_stats(self, path):
    # Python asks this right before it reads a module's source: what the file is now is what the module is made from.
    file = os.path.normcase(path)
    if file.endswith('.py') and not file.startswith(_HOME) and os.sep + 'site-packages' + os.sep not in file:
        _own[(self.name, path)] = _state(path)
    return _real_stats(self, path)

importlib.machinery.SourceFileLoader.path_stats = _path_stats

class _Again:
    # A forgotten module is found again where it was read from, when nothing else finds it by its name: its folder led
    # sys.path only while the file that imported it ran, and a script given as text imports it by the name alone.
    @staticmethod
    def find_spec(name, path=None, target=None):
        file = _where.get(name)
        if file is None or not os.path.isfile(file):
            return None
        return importlib.util.spec_from_file_location(name, file)

def _reread():
    # None, or (the modules whose files changed - each (name, file) -, the names of all that were forgotten for it).
    if _Again not in sys.meta_path:
        sys.meta_path.append(_Again)
    # And a file made a moment ago is found: Python keeps each folder's listing until the folder's time changes, and a
    # file added within the same tick of the clock as the listing was taken does not change it (measured: an import of
    # a neighbour written just before the run failed with ModuleNotFoundError, one run in two).
    importlib.invalidate_caches()
    loaded = list(sys.modules.items())
    compiled = {name.partition('.')[0] for name, module in loaded if str(getattr(module, '__file__', '')).lower().endswith('.pyd')}
    own = []
    for name, module in loaded:
        file = getattr(module, '__file__', None)
        was = _own.get((name, file)) if isinstance(file, str) else None
        if was is not None and name.partition('.')[0] not in compiled and os.path.isfile(file):
            own.append((name, file, module, was))
    changed = [(name, file) for name, file, module, was in own if _changed(file, was)]
    if not changed:
        return None
    for name, file, module, was in own:
        sys.modules.pop(name, None)
        _own.pop((name, file), None)
        _old.add(module)
        _where[name] = file
        linecache.cache.pop(file, None)
    return changed, [name for name, file, module, was in own]

def _some(words, most):
    return ', '.join(words[:most]) + (' and %d more' % (len(words) - most) if len(words) > most else '')

def _said(reread):
    # What the run's report says of it, in whole lines - with the names runs before this one left in the kept namespace
    # that still hold an old version now, the run over: a forgotten module itself, or a function or class of one that
    # the module by that name no longer has. (A plain value taken from one - a number, a list - cannot be told.)
    changed, forgotten = reread
    names = []
    for name, value in list(_main.__dict__.items()):
        if isinstance(value, types.ModuleType):
            if value in _old and sys.modules.get(value.__name__) is not value:
                names.append(name)
        elif isinstance(value, (types.FunctionType, type)):
            home = getattr(value, '__module__', None)
            if isinstance(home, str) and home in _where and getattr(sys.modules.get(home), value.__name__, None) is not value:
                names.append(name)
    text = ('[i] YOUR MODULES WERE READ AGAIN: changed on disk since it was imported - %s. So that an import reads each as it is '
            'now, these were forgotten before the script ran: %s.\n') % (_some(['%s (%s)' % one for one in changed], 5), _some(forgotten, 20))
    if names:
        text += ('[!] Names kept from earlier calls still hold the old version: %s - import them again (a value taken out of '
                 'a module, a number or a list, is not checked).\n') % _some(names, 20)
    return text

def _hiding(names):
    # The names among these that hide one of Python's own - type = 'text' hides type() - for every run that comes after
    # in the kept namespace. (A name set to Python's own value hides nothing.)
    own = builtins.__dict__
    return {name for name, value in names.items() if name in own and not name.startswith('_') and value is not own[name]}

def _settle():
    # After a run, however it ended: __main__ is the kept module, and what a file's run lent to sys is taken back.
    global _lent
    sys.modules['__main__'] = _main
    _main.__dict__.pop('__file__', None)
    sys.argv = ['']
    folder, _lent = _lent, None
    if folder is not None:
        try:
            sys.path.remove(folder)
        except ValueError:
            pass

def _clean(text):
    # Text that can always be handed over as UTF-8: a lone surrogate goes as its escape.
    return text.encode('utf-8', 'backslashreplace').decode('utf-8')

def _line(error, label):
    # The line of the script itself: a syntax error of the script names its own; otherwise the deepest frame that is the script's.
    if isinstance(error, SyntaxError) and error.filename == label and error.lineno:
        return error.lineno
    line = 0
    step = error.__traceback__
    while step is not None:
        if step.tb_frame.f_code.co_filename == label and step.tb_lineno:
            line = step.tb_lineno
        step = step.tb_next
    return line

def _text(error, label, line):
    # That line's text, as Python read it (a file's by its own coding).
    if isinstance(error, SyntaxError) and error.filename == label and error.text:
        return error.text.strip()
    return linecache.getline(label, line).strip() if line else ''

def _hinted(error):
    # The lines the host's modules add after an error's traceback (_hints) - what it should have been written as.
    said = ''
    for hint in _hints:
        try:
            words = hint(error)
        except Exception:
            words = ''
        if words:
            said += words if words.endswith('\n') else words + '\n'
    return said

def _trace(error, label):
    # The traceback as Python prints it, from the script's first frame on: what ran the script is left out, and an error
    # that never reached a frame of the script (its syntax, say) comes without frames. The frames of a file in _quiet -
    # a module of the host's that asked for it - are left out too: the script's own lines stay, down to the one that
    # called into that module.
    # The same for every error printed with it - the one it was raised from, the one being handled when it was raised,
    # the ones of a group: each has a traceback of its own.
    # (No label - a function the host called, _call: from its first frame on, this file's own left out as well.)
    step = error.__traceback__
    while label is not None and step is not None and step.tb_frame.f_code.co_filename != label:
        step = step.tb_next
    shown = traceback.TracebackException(type(error), error, step)
    seen = set()
    todo = [shown]
    while todo:
        one = todo.pop()
        if one is None or id(one) in seen:
            continue
        seen.add(id(one))
        one.stack = traceback.StackSummary.from_list([frame for frame in one.stack if frame.filename not in _quiet and frame.filename != _HERE])
        todo.append(one.__cause__)
        todo.append(one.__context__)
        todo.extend(getattr(one, 'exceptions', None) or ())
    return ''.join(shown.format())

def _remember(label, source):
    # A script given as text has no file a traceback could read its lines from: linecache is given them.
    linecache.cache[label] = (len(source), None, source.splitlines(True), label)
    if label in _labels:
        _labels.remove(label)
    _labels.append(label)
    while len(_labels) > 64:
        linecache.cache.pop(_labels.pop(0), None)

)KIDMCP"
R"KIDMCP(
def _as_text(result):
    # run_python text=true (2026-11-30): a str as it is - no quotes, no escapes; anything else as indesign.es_str spells it
    # (ExtendScript's String()), for a caller that compares the value as text.
    if isinstance(result, str):
        return result
    # (2026-12-20) What ExtendScript's String() has no shape for stays Python's: a dict read "[object dict]", and a list of
    # tuples came out as one run of commas - a tryout's caller could not tell the rows apart, and sent each script twice.
    if isinstance(result, (dict, set, frozenset)):
        return repr(result)
    if isinstance(result, (list, tuple)) and any(isinstance(item, (list, tuple, dict, set, frozenset)) for item in result):
        return repr(result)
    host = _modules.get('indesign')
    if host is not None and hasattr(host, 'es_str'):
        return host.es_str(result)
    return str(result)

def _run(source, label, path, fresh, given=(), as_text=False):
    global _lent
    _streams()
    sys.modules.update(_modules)    # whatever a script before did to them in sys.modules
    _sink.take()
    has = False
    none = False
    value = ''
    value_cut = False
    error = ''
    line = 0
    text = ''
    reread = None
    hid = None
    note = ''
    text_note = ''
    if fresh:
        module = types.ModuleType('__main__')
        names = module.__dict__
        names['__builtins__'] = builtins
        sys.modules['__main__'] = module
    else:
        names = _main.__dict__
    if path:
        names['__file__'] = path
        sys.argv = [path]
        _lent = path.rpartition('\\')[0]
        sys.path.insert(0, _lent)
    try:
        try:
            reread = _reread()
        except Exception as failed:
            # The look for changed files is no reason not to run the script: it runs, and the report says the look failed.
            note = '[!] whether a module of your own files changed on disk could not be looked up: %r\n' % (failed,)
        if _begin is not None:
            _begin(given, names)
        if not fresh:
            hid = _hiding(names)
        if isinstance(source, str):
            _remember(label, source)
        tree = ast.parse(source, label, 'exec')
        last = None
        if tree.body and isinstance(tree.body[-1], ast.Expr):
            last = ast.Expression(tree.body.pop().value)
        exec(compile(tree, label, 'exec'), names)
        if last is not None:
            result = eval(compile(last, label, 'eval'), names)
            if result is None:
                none = True
            else:
                if as_text:
                    try:
                        value = _as_text(result)
                    except Exception as failed:
                        value = repr(result)
                        text_note = '[!] text=true: the value could not be put as text (%r) - its repr() stands.\n' % (failed,)
                else:
                    value = repr(result)
                has = True
                if _gave is not None:
                    try:
                        _gave(result)
                    except Exception:
                        pass
    except BaseException as raised:
        error = _trace(raised, label) + _hinted(raised)
        line = _line(raised, label)
        text = _text(raised, label, line)
    _settle()
    if reread is not None:
        note = _said(reread)
    note += text_note
    if hid is not None:
        # A run among the kept names: the ones it leaves that hide Python's own are said by it - the run that fails for
        # them is a later one, anybody's - and a run that fails among such names left before it is told of them.
        now = _hiding(_main.__dict__)
        if now - hid:
            note += ("[!] THIS CALL LEFT NAMES THAT HIDE PYTHON'S OWN: %s - every later call, of every client, finds them where it "
                     "means Python's (type(x) fails: 'not callable'). del %s gives Python's back.\n") % (_some(sorted(now - hid), 12), sorted(now - hid)[0])
        elif error and now:
            note += ("[i] Names kept from earlier calls hide Python's own: %s - when this error is one of them used as Python's, "
                     "del it.\n") % _some(sorted(now), 12)
    if len(value) > _LIMIT:
        value = value[:_LIMIT]
        value_cut = True
    if len(error) > _LIMIT:
        error = error[:_LIMIT] + '\n[the traceback is longer: cut here]\n'
    printed, printed_cut = _sink.take()
    return (has, _clean(value), value_cut, _clean(printed), printed_cut, _clean(error), line, _clean(text), none, _clean(note))

def _spot(error):
    # The line where it went wrong that is a script's own - the deepest frame that is neither this file's nor a quiet
    # module's - and that line's text.
    line = 0
    name = ''
    step = error.__traceback__
    while step is not None:
        file = step.tb_frame.f_code.co_filename
        if file != _HERE and file not in _quiet and step.tb_lineno:
            line = step.tb_lineno
            name = file
        step = step.tb_next
    return line, (linecache.getline(name, line).strip() if line else '')

def _call(module, function, values, nested):
    # A function of one of the host's own modules, called by the host with what it hands it; the report is _run's.
    # Outside a run it is a run of its own. nested - inside a script's run - it is a call of that run: what it prints is
    # the run's, and a stop of the run (KeyboardInterrupt) is not the call's to report - it goes on to the script.
    if not nested:
        _streams()
        sys.modules.update(_modules)
        _sink.take()
    has = False
    none = False
    value = ''
    error = ''
    line = 0
    text = ''
    try:
        result = getattr(_modules[module], function)(*values)
        if result is None:
            none = True
        else:
            value = repr(result)
            has = True
    except BaseException as raised:
        if nested and isinstance(raised, KeyboardInterrupt):
            raise
        error = _trace(raised, None) + _hinted(raised)
        line, text = _spot(raised)
    value_cut = len(value) > _LIMIT
    if value_cut:
        value = value[:_LIMIT]
    if len(error) > _LIMIT:
        error = error[:_LIMIT] + '\n[the traceback is longer: cut here]\n'
    printed, printed_cut = ('', False) if nested else _sink.take()
    return (has, _clean(value), value_cut, _clean(printed), printed_cut, _clean(error), line, _clean(text), none, '')

def _rest():
    # _run was thrown out of before it could report (a stop that insists lands anywhere): what is left to hand over.
    _settle()
    printed, printed_cut = _sink.take()
    return (_clean(printed), printed_cut)

def _shutdown():
    # The process is ending and the interpreter is not finalized: do what a script's author counts on, and nothing that waits.
    import atexit, gc
    run = getattr(atexit, '_run_exitfuncs', None)
    if run is not None:
        try:
            run()
        except BaseException:
            pass
    try:
        _main.__dict__.clear()
        gc.collect()
    except BaseException:
        pass
)KIDMCP";
}

#endif // __KIDMCPPythonBootstrap_h__
