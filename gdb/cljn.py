import re
import gdb
from itertools import count

# Ignore GC bits.
handle SIGPWR nostop noprint
handle SIGXCPU nostop noprint

def cljn_address(oref):
    data_ptr = oref["data"].format_string(raw=True)
    return re.search("(0x[0-9a-fA-F]+)", data_ptr).group(1)

def py_str(val):
    match = re.search("0x([0-9a-fA-F]{12}) (.*)", str(val))
    edn_str = match.group(2)
    return edn_str[1:-1].replace('\\"', '"').replace("\\\\", "\\")

def cljn_to_string(val):
    address = cljn_address(val)
    eval_result = gdb.parse_and_eval(f"cljn_to_string((cljn_object_ref){address})")
    return py_str(eval_result)

def cljn_truthy(val):
    address = cljn_address(val)
    return int(gdb.parse_and_eval(f"cljn_truthy((cljn_object_ref){address})")) != 0

def cljn_call(var_name, val):
    address = cljn_address(val)
    resolve_var = f'cljn_eval(cljn_read_string_c("{var_name}"))'
    cljn_call1 = f'cljn_call1({resolve_var}, (cljn_object_ref){address})'
    return gdb.parse_and_eval(f'(cljn::runtime::object_ref){{(cljn::runtime::object*){cljn_call1}}}')

def cljn_to_code_string(val):
    address = cljn_address(val)
    eval_result = gdb.parse_and_eval(f"cljn_to_code_string((cljn_object_ref){address})")
    return py_str(eval_result)

def cljn_pr_str(val):
    try:
        return cljn_to_code_string(val)
    except Exception as e:
        return str(repr(e))

def cljn_type(val):
    try:
        return cljn_to_string(cljn_call("type", val))
    except Exception as e:
        return str(repr(e))

def cljn_first(val):
    return cljn_call("first", val)

def cljn_second(val):
    return cljn_call("second", val)

def cljn_rest(val):
    return cljn_call("rest", val)

def cljn_seq(val):
    return cljn_call("seq", val)

def cljn_map(val):
    return cljn_truthy(cljn_call("map?", val))

def cljn_coll(val):
    return cljn_truthy(cljn_call("coll?", val))

def cljn_seqable(val):
    return cljn_truthy(cljn_call("seqable?", val))

class cljn_print_item:
    def __init__(self, val):
        self.val = val
    def to_string(self):
        try:
            return cljn_pr_str(self.val)
        except Exception as e:
            return str(repr(e))

class cljn_print_map:
    def __init__(self, val):
        self.val = val
    def to_string(self):
        return cljn_pr_str(self.val)
    def children(self):
        try:
            head = cljn_seq(self.val)
            for i in count():
                if not cljn_truthy(cljn_seq(head)):
                    break
                else:
                    entry = cljn_first(head)
                    yield cljn_pr_str(cljn_first(entry)), cljn_second(entry)
                    head = cljn_rest(head)
        except Exception as e:
            yield str(repr(e))

class cljn_print_seq:
    def __init__(self, val):
        self.val = val
    def to_string(self):
        return cljn_pr_str(self.val)
    def children(self):
        try:
            head = self.val
            for i in count():
                if not cljn_truthy(cljn_seq(head)):
                    break
                else:
                    yield str(i), cljn_first(head)
                    head = cljn_rest(head)
        except Exception as e:
            yield str(repr(e))

def cljn_box_type(val):
    address = cljn_address(val)
    canonical_type = gdb.parse_and_eval(f"cljn_box_type((cljn_object_ref){address})")
    match = re.search("0x([0-9a-fA-F]{12}) (.*)", str(canonical_type))
    return match.group(2)[1:-1].replace('\\"', '"').rstrip()

def gdb_lookup_type(type_name):
    if type_name.endswith('*'):
        return gdb.lookup_type(type_name[:-1].rstrip()).pointer()
    else:
        return gdb.lookup_type(type_name).pointer()

class cljn_print_opaque_box:
    def __init__(self, val):
        self.val = val
    def to_string(self):
        return cljn_box_type(self.val)
    def children(self):
        try:
            address = cljn_address(self.val)
            canonical_type = cljn_box_type(self.val)
            value = gdb.parse_and_eval(f'cljn_unbox("{canonical_type}", (cljn_object_ref){address})')
            yield "data", value.cast(gdb_lookup_type(canonical_type)).dereference()
        except Exception as e:
            yield str(repr(e)), self.val["data"]

def cljn_runtime_oref(val):
    try:
        t = cljn_type(val)
        if t == "opaque_box":
            return cljn_print_opaque_box(val)
        if cljn_map(val):
            return cljn_print_map(val)
        if cljn_seqable(val):
            return cljn_print_seq(val)
        else:
            return cljn_print_item(val)
    except Exception as e:
        return str(repr(e))

def get_type_name(val):
    return str(val.type.unqualified().strip_typedefs())

def cljn_pretty_print(val):
    type_name = get_type_name(val)
    if type_name.startswith("cljn::runtime::oref"):
        return cljn_runtime_oref(val)

gdb.pretty_printers.append(cljn_pretty_print)

# We could filter these, if we want, but they're quite helpful.
cljn_internal_frames = (
#    "cljn::analyze",
#    "cljn::evaluate",
#    "cljn::runtime::apply_to",
#    "cljn::runtime::dynamic_call",
#    "cljn::runtime::obj",
#    "cljn::runtime::oref",
#    "cljn::runtime::visit_seqable",
)

class ClojureNativeFrameFilter:
    def __init__(self):
        self.name = "cljn"
        self.priority = 100
        self.enabled = True
        gdb.frame_filters[self.name] = self
    def filter(self, frame_iter):
        for f in frame_iter:
            frame = f.inferior_frame()
            name = frame.name() if frame else None
            if name and name.startswith(cljn_internal_frames):
                continue
            yield ClojureNativeFrameDecorator(f)

class ClojureNativeFrameDecorator(gdb.FrameDecorator.FrameDecorator):
    def __init__(self, fobj):
        super().__init__(fobj)

    def filename(self):
        frame = self.inferior_frame()
        if frame:
            sal = frame.find_sal()
            if sal and sal.symtab:
                return sal.symtab.fullname()
        return super().filename()

    def frame_locals(self):
        orig = self.inferior_frame()
        if orig is None:
            return iter([])
        try:
            block = orig.block()
        except RuntimeError:
            return iter([])

        return ((sym, sym.value(orig)) for sym in block
                if sym.is_variable and not re.match(r'^v\d+$', sym.name))


ClojureNativeFrameFilter()
