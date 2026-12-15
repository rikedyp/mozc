"""SPIKE: repository rule exposing a system wxWidgets found through wx-config.

wxWidgets ships no pkg-config file, so //bazel:pkg_config_repository.bzl cannot
be used. This covers Linux with a distro wxWidgets only; Windows and macOS would
need a prebuilt wxWidgets tree (as Qt is handled) or rules_foreign_cc.
"""

_BUILD = """
load("@rules_cc//cc:cc_library.bzl", "cc_library")

cc_library(
    name = "wx",
    hdrs = glob([{hdrs}], allow_empty = True),
    defines = [{defines}],
    includes = [{includes}],
    linkopts = [{linkopts}],
    visibility = ["//visibility:public"],
)
"""

def _quote(items):
    return ", ".join(['"%s"' % i for i in items])

def _impl(repo_ctx):
    binary = repo_ctx.which("wx-config")
    if not binary:
        repo_ctx.file("BUILD.bazel", _BUILD.format(hdrs = "", defines = "", includes = "", linkopts = ""))
        return
    cflags = repo_ctx.execute([binary, "--cxxflags"]).stdout.strip().split(" ")
    libs = repo_ctx.execute([binary, "--libs"] + repo_ctx.attr.components).stdout.strip().split(" ")
    includes = [f[len("-I/"):] for f in cflags if f.startswith("-I/")]
    for path in includes:
        repo_ctx.symlink("/" + path, path)
    repo_ctx.file("BUILD.bazel", _BUILD.format(
        hdrs = _quote([i + "/**" for i in includes]),
        defines = _quote([f[2:] for f in cflags if f.startswith("-D")]),
        includes = _quote(includes),
        linkopts = _quote([f for f in libs if f.startswith("-l") or f == "-pthread"]),
    ))

wx_config_repository = repository_rule(
    implementation = _impl,
    configure = True,
    local = True,
    attrs = {"components": attr.string_list(default = ["core,base"])},
)
