using Libdl

const _libpath = Ref{String}("librandompack")
const _libhandle = Ref{Ptr{Cvoid}}(C_NULL)

function _dlopen_flags()
  flags = Libdl.RTLD_GLOBAL
  if Sys.islinux()
    flags |= Libdl.RTLD_DEEPBIND
  end
  return flags
end

function _dev_install_lib()::String
  prefix = normpath(joinpath(@__DIR__, "..", "..", "install"))
  if Sys.isapple()
    return joinpath(prefix, "lib", "librandompack.dylib")
  elseif Sys.iswindows()
    return joinpath(prefix, "bin", "librandompack.dll")
  else
    return joinpath(prefix, "lib", "librandompack.so")
  end
end

function _choose_libpath()::String
  p = get(ENV, "RANDOMPACK_LIB", "")
  if !isempty(p)
    return p
  end
  devlib = _dev_install_lib()
  if isfile(devlib)
    return devlib
  end
  jll = Base.require(@__MODULE__, :Randompack_jll)
  return jll.librandompack_path
end

const _u01_ptr = Ref{Ptr{Cvoid}}(C_NULL)
const _norm_ptr = Ref{Ptr{Cvoid}}(C_NULL)
const _gamma_ptr = Ref{Ptr{Cvoid}}(C_NULL)

function __init__()
  path = _choose_libpath()
  handle = Libdl.dlopen(path, _dlopen_flags())
  version = Libdl.dlsym_e(handle, :randompack_version)
  if version == C_NULL || VersionNumber(unsafe_string(ccall(version, Cstring, ()))) < v"0.1.12"
    Libdl.dlclose(handle)
    error("Randompack requires C library 0.1.12 or later; please update $path")
  end
  _libpath[] = path
  _libhandle[] = handle
  _u01_ptr[] = Libdl.dlsym(handle, :randompack_u01)
  _norm_ptr[] = Libdl.dlsym(handle, :randompack_norm)
  _gamma_ptr[] = Libdl.dlsym(handle, :randompack_gamma)
end
