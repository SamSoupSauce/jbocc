Name:           jbocc
Version:        0.7.1
Release:        1%{?dist}
Summary:        Lojban-inspired compiler targeting native assembly, WebAssembly, and firmware

License:        MPL-2.0
URL:            https://github.com/SamSoupSauce/jbocc
Source0:        https://github.com/SamSoupSauce/jbocc/archive/refs/tags/v%{version}.tar.gz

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
* Tue Dec 22 2026 SamSoupSauce <https://github.com/SamSoupSauce/jbocc/issues> - 0.7.1-1
- Initial RPM package for jbocc
