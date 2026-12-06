# -*- coding: utf-8 -*-
"""fetch_assets.py — 下载并解包 my_script_cpp 所需的第三方资产。

使用 Python 标准库 urllib 与 zipfile 下载并解包，无第三方依赖。

产物:
  third_party/onnxruntime/include/onnxruntime_c_api.h
  third_party/onnxruntime/include/onnxruntime_ep_c_api.h
  third_party/onnxruntime/lib/onnxruntime.dll
  models/ch_PP-OCRv4_det_infer.onnx
  models/ch_PP-OCRv4_rec_infer.onnx
  third_party/stb/stb_image.h
  third_party/stb/stb_image_resize2.h
"""
import json
import os
import sys
import urllib.request
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

ONNXRUNTIME_VERSION = "1.25.1"
RAPIDOCR_VERSION = "1.4.4"

STB_URLS = {
    "stb_image.h": [
        "https://raw.githubusercontent.com/nothings/stb/master/stb_image.h",
        "https://cdn.jsdelivr.net/gh/nothings/stb@master/stb_image.h",
    ],
    "stb_image_resize2.h": [
        "https://raw.githubusercontent.com/nothings/stb/master/stb_image_resize2.h",
        "https://cdn.jsdelivr.net/gh/nothings/stb@master/stb_image_resize2.h",
    ],
}


def download(url, timeout=300):
    print("GET %s" % url)
    req = urllib.request.Request(url, headers={"User-Agent": "my_script_cpp/fetch"})
    return urllib.request.urlopen(req, timeout=timeout).read()


def pypi_wheel(pkg, version, platform="win_amd64", prefer_cp=None):
    data = json.loads(
        download("https://pypi.org/pypi/%s/%s/json" % (pkg, version)).decode("utf-8")
    )
    wheels = [u for u in data["urls"] if u["packagetype"] == "bdist_wheel"]
    if prefer_cp:
        for u in wheels:
            if platform in u["filename"] and prefer_cp in u["filename"]:
                return u["url"], u["filename"]
    for u in wheels:
        if platform in u["filename"]:
            return u["url"], u["filename"]
    raise RuntimeError("no %s wheel for %s==%s" % (platform, pkg, version))


def extract_member(zf, member, dest):
    data = zf.read(member)
    path = os.path.join(ROOT, dest)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)
    print("  -> %s (%d bytes)" % (dest, len(data)))


def download_first(urls, label):
    last = None
    for u in urls:
        try:
            return download(u)
        except Exception as e:  # noqa
            last = e
    raise RuntimeError("%s download failed: %s" % (label, last))


def ort_header_urls(filename):
    sub = "v%s/include/onnxruntime/core/session/%s" % (ONNXRUNTIME_VERSION, filename)
    return [
        "https://raw.githubusercontent.com/microsoft/onnxruntime/" + sub,
        "https://cdn.jsdelivr.net/gh/microsoft/onnxruntime@" + sub,
    ]


def fetch_onnxruntime():
    url, fname = pypi_wheel(
        "onnxruntime", ONNXRUNTIME_VERSION, platform="win_amd64", prefer_cp="cp313"
    )
    data = download(url)
    ort_dir = os.path.join(ROOT, "third_party", "onnxruntime")
    os.makedirs(ort_dir, exist_ok=True)
    wheel = os.path.join(ort_dir, fname)
    with open(wheel, "wb") as f:
        f.write(data)
    with zipfile.ZipFile(wheel) as zf:
        names = zf.namelist()
        for n in names:
            base = os.path.basename(n)
            if base in ("onnxruntime.dll", "onnxruntime_providers_shared.dll"):
                extract_member(zf, n, "third_party/onnxruntime/lib/" + base)
    os.remove(wheel)

    # wheel 不带 C 头文件；若仓库已有打过 GCC 4.9 补丁的头文件则保留，缺失时才下载
    inc_dir = os.path.join(ort_dir, "include")
    os.makedirs(inc_dir, exist_ok=True)
    c_api_path = os.path.join(inc_dir, "onnxruntime_c_api.h")
    if os.path.exists(c_api_path):
        print("  -> keep existing third_party/onnxruntime/include/onnxruntime_c_api.h")
    else:
        data = download_first(ort_header_urls("onnxruntime_c_api.h"), "onnxruntime_c_api.h")
        data = data.replace(
            b"(__cplusplus >= 201103L)",
            b"(__cplusplus >= 201703L) /* PATCHED for GCC 4.9 C++11 */",
        )
        with open(c_api_path, "wb") as f:
            f.write(data)
        print("  -> third_party/onnxruntime/include/onnxruntime_c_api.h (%d bytes)" % len(data))

    ep_api_path = os.path.join(inc_dir, "onnxruntime_ep_c_api.h")
    if os.path.exists(ep_api_path):
        print("  -> keep existing third_party/onnxruntime/include/onnxruntime_ep_c_api.h")
    else:
        data = download_first(ort_header_urls("onnxruntime_ep_c_api.h"), "onnxruntime_ep_c_api.h")
        with open(ep_api_path, "wb") as f:
            f.write(data)
        print("  -> third_party/onnxruntime/include/onnxruntime_ep_c_api.h (%d bytes)" % len(data))
    print("onnxruntime ok")


def fetch_rapidocr():
    url, fname = pypi_wheel("rapidocr_onnxruntime", RAPIDOCR_VERSION)
    data = download(url)
    models_dir = os.path.join(ROOT, "models")
    os.makedirs(models_dir, exist_ok=True)
    wheel = os.path.join(models_dir, fname)
    with open(wheel, "wb") as f:
        f.write(data)
    with zipfile.ZipFile(wheel) as zf:
        for n in zf.namelist():
            base = os.path.basename(n)
            if base in ("ch_PP-OCRv4_det_infer.onnx", "ch_PP-OCRv4_rec_infer.onnx"):
                extract_member(zf, n, "models/" + base)
    os.remove(wheel)
    print("rapidocr models ok")


def fetch_stb():
    stb_dir = os.path.join(ROOT, "third_party", "stb")
    os.makedirs(stb_dir, exist_ok=True)
    for name, urls in STB_URLS.items():
        data = download_first(urls, "stb " + name)
        path = os.path.join(stb_dir, name)
        with open(path, "wb") as f:
            f.write(data)
        print("  -> third_party/stb/%s (%d bytes)" % (name, len(data)))


def main():
    tasks = sys.argv[1:] or ["onnxruntime", "rapidocr", "stb"]
    for t in tasks:
        print("== fetch %s ==" % t)
        if t == "onnxruntime":
            fetch_onnxruntime()
        elif t == "rapidocr":
            fetch_rapidocr()
        elif t == "stb":
            fetch_stb()
        else:
            print("unknown task: %s" % t)
            sys.exit(1)
    print("done")


if __name__ == "__main__":
    main()
