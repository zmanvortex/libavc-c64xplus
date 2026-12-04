metaonly module LIBAVCDEC inherits ti.sdo.ce.video2.IVIDDEC2
{
    readonly config vpad.codecs.libavcdec.LIBAVCDEC.Module alg =
        vpad.codecs.libavcdec.LIBAVCDEC;

    override readonly config String ialgFxns =
        "LIBAVCDEC_VPAD_IVIDDEC2";
}
