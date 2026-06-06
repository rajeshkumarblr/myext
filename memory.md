# PostgreSQL Extension Development Memory Document

This document summarizes the progress, design choices, and technical details of custom PostgreSQL extension development under the `myext/` workspace.

---

## 1. Project Goal & Context
The goal is to build practice PostgreSQL extensions to demonstrate mastery of:
* Shared memory & Process structure
* Hooks & Executor interceptors
* Background Workers (`bgworker`) & SPI (Server Programming Interface)
* Language fluency in C/C++ (and potentially Rust/pgrx)

---

## 2. Directory Structure
All practice extensions are housed under the top-level directory `myext/`:
* `myext/myhello/`: Simple UDF extension.
* `myext/mybgworker/`: Background worker extension.

---

## 3. Extension 1: `myhello` (Completed & Verified)
A simple C-based extension exporting a User Defined Function (UDF).

* **UDF**: `myecho(text) RETURNS text`
* **Behavior**: Prepends `"Hello "` to the user-supplied string.
* **C Source File**: [src/myhello.c](file:///home/rajesh/proj/myext/myhello/src/myhello.c)
* **SQL Installer**: [myhello--0.0.1.sql](file:///home/rajesh/proj/myext/myhello/myhello--0.0.1.sql)
* **Status**: Compiled, installed via `sudo make install`, and successfully verified using:
  ```sql
  CREATE EXTENSION myhello;
  SELECT myecho('World'); -- Returns "Hello World"
  ```

---

## 4. Extension 2: `mybgworker` (In Progress)
A custom background worker demonstrating Postgres process architecture, latch mechanics, transaction handling, and SPI execution.

* **Behavior**: Wakes up every 10 seconds, opens a transaction, and inserts a log entry (`"Worker iteration X"`) into `public.mybgworker_log` using SPI. It gracefully handles SIGTERM and database shutdown.
* **Features**:
  * **Static Registration**: Automatically starts with Postgres if added to `shared_preload_libraries` in `postgresql.conf`.
  * **Dynamic Registration**: Can be registered at runtime without restarting the server by executing `SELECT start_mybgworker();`.
* **C Source File**: [src/mybgworker.c](file:///home/rajesh/proj/myext/mybgworker/src/mybgworker.c)
* **SQL Installer**: [mybgworker--0.0.1.sql](file:///home/rajesh/proj/myext/mybgworker/mybgworker--0.0.1.sql)
* **Status**: Completed & Verified. Compiled, installed via `sudo make install`, and successfully verified dynamically using `SELECT start_mybgworker();` to log to `public.mybgworker_log` table.

---

## 5. Key Technical Concepts Learned
* **Peer Authentication**: By default, local connections via Unix domain sockets require the database user to match the OS user (`rajesh`). To connect as `postgres` without matching the OS user, connect over the TCP loopback interface:
  ```bash
  psql -h 127.0.0.1 -U postgres -d postgres
  ```
* **LLVM Bitcode (`.bc` files)**: Generated automatically by the PGXS build infrastructure using Clang. These bitcode files are loaded by PostgreSQL's JIT (Just-In-Time) compiler to optimize/inline custom C functions directly in execution plans.
* **GCC vs Clang in PGXS**:
  * **GCC**: Compiles the main runtime shared library (`.so`).
  * **Clang**: Compiles the LLVM intermediate representation / bitcode (`.bc`) for JIT optimization.
