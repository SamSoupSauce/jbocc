Name:           jbocc
Version:        0.9.2
Release:        1%{?dist}
Summary:        Lojban-inspired compiler targeting native assembly, WebAssembly, and firmware

License:        MPL-2.0
URL:            https://github.com/jbo-org/compiler
Source0:        https://github.com/jbo-org/compiler/archive/refs/tags/v%{version}.tar.gz

BuildRequires:  cmake >= 3.16
BuildRequires:  gcc

%description
jbocc is a compiler for a small subset of Lojban with compile-time math,
typed functions, structs, collections, operator overloading, and bare-metal
hardware built-ins. It compiles to native assembly, WebAssembly, or bare-metal
firmware without generating C.

%prep
%autosetup -n jbocc-%{version}

%build
cmake -B build -S . \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=%{_prefix} \
    -DBUILD_TESTING=OFF
cmake --build build --parallel %{?_smp_mflags}

%install
DESTDIR=%{buildroot} cmake --install build

%files
%license LICENSE
%doc README.md
%{_bindir}/jbocc
%{_datadir}/jbocc/
%{_docdir}/jbocc/

%changelog
* Wed Dec 23 2026 jbo-org <https://github.com/jbo-org/compiler/issues> - 0.9.2-1
- Release v0.9.2
