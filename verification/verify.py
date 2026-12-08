"""Build, package and verify a Release installation against the pinned C# source."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
REVISION = "0f8899ff8372f6fd5b0d374a1c6b532b7c4cf92f"


def run(*command, **kwargs):
    subprocess.run(command, check=True, **kwargs)


def reference_cases(checkout, work):
    archive = work / "reference.zip"
    run("git", "-C", checkout, "archive", "--format=zip", "-o", archive, REVISION, "src", "tests")
    with zipfile.ZipFile(archive) as source:
        source.extractall(work / "dotnet")
    shutil.copytree(ROOT / "verification/reference", work / "reference")
    project = work / "reference/Oracle.csproj"
    feed = work / "feed"
    feed.mkdir()
    run("dotnet", "restore", project, "--source", feed)
    run("dotnet", "build", project, "--no-restore", "-c", "Release", "-o", work / "oracle")
    cases = work / "expected.tsv"
    fixtures = work / "dotnet/tests/Aspose.Imaging.Foss.Tests/TestData"
    with cases.open("wb") as output:
        run("dotnet", work / "oracle/Oracle.dll", fixtures, stdout=output)
    return cases


def build_and_test(source, build, *options):
    run("cmake", "-S", source, "-B", build, "-DCMAKE_BUILD_TYPE=Release", *options)
    run("cmake", "--build", build, "--config", "Release", "--parallel")
    run("ctest", "--test-dir", build, "-C", "Release", "--output-on-failure", "--no-tests=error")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path, help="local checkout of Aspose.Imaging.Foss (C#)")
    parser.add_argument("--build-dir", type=Path, default=Path("build-release"))
    args = parser.parse_args()
    build = args.build_dir.resolve()
    build_and_test(ROOT, build, "-DBUILD_TESTING=ON")
    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)
        run("cpack", "--config", build / "CPackConfig.cmake", "-C", "Release", "-B", work / "package")
        package, = (work / "package").glob("*.zip")
        with zipfile.ZipFile(package) as binary:
            binary.extractall(work / "installed")
        prefix, = (work / "installed").iterdir()
        cases = reference_cases(args.reference.resolve(), work)
        build_and_test(ROOT / "verification/consumer", work / "consumer",
                       f"-DPACKAGE_PREFIX={prefix}", f"-DREFERENCE_CASES={cases}")
        shutil.copy2(package, build / package.name)
        print(f"Verified {build / package.name}")


if __name__ == "__main__":
    main()
