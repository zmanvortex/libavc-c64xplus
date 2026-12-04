function getLibs(prog)
{
    if (prog.build.target.isa == "64P") {
        var lib = "lib/libavcdec.l64P";
        print("    will link with " + this.$name + ":" + lib);
        return lib;
    }

    return null;
}
