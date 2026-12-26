// The CPU class for RV32I.json, written by ptsim; don't edit it.
// SPDX-License-Identifier: MIT
// The machine file it was written from keeps its own licence.

using System;
using System.Collections.Generic;
using System.Linq;

using Antmicro.Renode.Core;
using Antmicro.Renode.Exceptions;
using Antmicro.Renode.Peripherals.CPU.Registers;
using Antmicro.Renode.Utilities.Binding;

using Endianess = ELFSharp.ELF.Endianess;

namespace Antmicro.Renode.Peripherals.CPU
{
    public class Riscva : TranslationCPU
    {
        public Riscva(string cpuType, IMachine machine, Endianess endianness = Endianess.LittleEndian)
            : base(cpuType, machine, endianness)
        {
        }

        // The library's PC is 0 after a reset: the first PC set (an ELF's entry) is where the CPU starts again.
        public override void Reset()
        {
            base.Reset();
            if(entryPointSet)
            {
                TlibSetEntryPoint(entryPoint);
            }
        }

        public override void SetRegister(int register, RegisterValue value)
        {
            if(!mapping.TryGetValue((RiscvaRegisters)register, out var r))
            {
                throw new RecoverableException($"Wrong register index: {register}");
            }
            SetRegisterValue32(r.Index, checked((uint)value));
        }

        public override RegisterValue GetRegister(int register)
        {
            if(!mapping.TryGetValue((RiscvaRegisters)register, out var r))
            {
                throw new RecoverableException($"Wrong register index: {register}");
            }
            return GetRegisterValue32(r.Index);
        }

        public override IEnumerable<CPURegister> GetRegisters()
        {
            return mapping.Values.OrderBy(x => x.Index);
        }

        [Register]
        public override RegisterValue PC
        {
            get
            {
                return GetRegisterValue32((int)RiscvaRegisters.PC);
            }

            set
            {
                SetRegisterValue32((int)RiscvaRegisters.PC, value);
                if(!entryPointSet)
                {
                    entryPoint = value;
                    entryPointSet = true;
                }
            }
        }

        public override string Architecture => "riscva";

        public override string GDBArchitecture => "riscv:rv32";

        public override List<GDBFeatureDescriptor> GDBFeatures
        {
            get
            {
                if(gdbFeatures.Any())
                {
                    return gdbFeatures;
                }

                var feature = new GDBFeatureDescriptor("org.gnu.gdb.riscv.cpu");
                feature.Registers.Add(new GDBRegisterDescriptor(0, 32, "zero", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(1, 32, "ra", "code_ptr"));
                feature.Registers.Add(new GDBRegisterDescriptor(2, 32, "sp", "data_ptr"));
                feature.Registers.Add(new GDBRegisterDescriptor(3, 32, "gp", "data_ptr"));
                feature.Registers.Add(new GDBRegisterDescriptor(4, 32, "tp", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(5, 32, "t0", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(6, 32, "t1", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(7, 32, "t2", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(8, 32, "fp", "data_ptr"));
                feature.Registers.Add(new GDBRegisterDescriptor(9, 32, "s1", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(10, 32, "a0", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(11, 32, "a1", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(12, 32, "a2", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(13, 32, "a3", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(14, 32, "a4", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(15, 32, "a5", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(16, 32, "a6", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(17, 32, "a7", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(18, 32, "s2", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(19, 32, "s3", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(20, 32, "s4", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(21, 32, "s5", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(22, 32, "s6", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(23, 32, "s7", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(24, 32, "s8", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(25, 32, "s9", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(26, 32, "s10", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(27, 32, "s11", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(28, 32, "t3", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(29, 32, "t4", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(30, 32, "t5", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(31, 32, "t6", "int"));
                feature.Registers.Add(new GDBRegisterDescriptor(32, 32, "pc", "code_ptr"));
                gdbFeatures.Add(feature);
                return gdbFeatures;
            }
        }

        public override string GetLLVMTriple(uint flags) => AllLLVMTriples[0];

        public override string[] AllLLVMTriples => new[] { "riscva" };

        public override string LLVMModel => Model;

        public override Endianess DisassemblyHexFormatting => Endianess.LittleEndian;

        protected override Interrupt DecodeInterrupt(int number)
        {
            throw InvalidInterruptNumberException;
        }

#pragma warning disable 649
        [Import]
        private readonly Action<uint> TlibSetEntryPoint;

        [Import(Name = "tlib_set_register_value_32")]
        private readonly Action<int, uint> SetRegisterValue32;

        [Import(Name = "tlib_get_register_value_32")]
        private readonly Func<int, uint> GetRegisterValue32;
#pragma warning restore 649

        private uint entryPoint;
        private bool entryPointSet;
        private readonly List<GDBFeatureDescriptor> gdbFeatures = new List<GDBFeatureDescriptor>();

        private static readonly Dictionary<RiscvaRegisters, CPURegister> mapping = new Dictionary<RiscvaRegisters, CPURegister>
        {
            { RiscvaRegisters.R0, new CPURegister(0, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R0" }) },
            { RiscvaRegisters.R1, new CPURegister(1, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R1" }) },
            { RiscvaRegisters.R2, new CPURegister(2, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R2" }) },
            { RiscvaRegisters.R3, new CPURegister(3, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R3" }) },
            { RiscvaRegisters.R4, new CPURegister(4, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R4" }) },
            { RiscvaRegisters.R5, new CPURegister(5, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R5" }) },
            { RiscvaRegisters.R6, new CPURegister(6, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R6" }) },
            { RiscvaRegisters.R7, new CPURegister(7, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R7" }) },
            { RiscvaRegisters.R8, new CPURegister(8, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R8" }) },
            { RiscvaRegisters.R9, new CPURegister(9, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R9" }) },
            { RiscvaRegisters.R10, new CPURegister(10, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R10" }) },
            { RiscvaRegisters.R11, new CPURegister(11, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R11" }) },
            { RiscvaRegisters.R12, new CPURegister(12, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R12" }) },
            { RiscvaRegisters.R13, new CPURegister(13, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R13" }) },
            { RiscvaRegisters.R14, new CPURegister(14, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R14" }) },
            { RiscvaRegisters.R15, new CPURegister(15, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R15" }) },
            { RiscvaRegisters.R16, new CPURegister(16, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R16" }) },
            { RiscvaRegisters.R17, new CPURegister(17, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R17" }) },
            { RiscvaRegisters.R18, new CPURegister(18, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R18" }) },
            { RiscvaRegisters.R19, new CPURegister(19, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R19" }) },
            { RiscvaRegisters.R20, new CPURegister(20, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R20" }) },
            { RiscvaRegisters.R21, new CPURegister(21, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R21" }) },
            { RiscvaRegisters.R22, new CPURegister(22, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R22" }) },
            { RiscvaRegisters.R23, new CPURegister(23, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R23" }) },
            { RiscvaRegisters.R24, new CPURegister(24, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R24" }) },
            { RiscvaRegisters.R25, new CPURegister(25, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R25" }) },
            { RiscvaRegisters.R26, new CPURegister(26, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R26" }) },
            { RiscvaRegisters.R27, new CPURegister(27, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R27" }) },
            { RiscvaRegisters.R28, new CPURegister(28, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R28" }) },
            { RiscvaRegisters.R29, new CPURegister(29, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R29" }) },
            { RiscvaRegisters.R30, new CPURegister(30, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R30" }) },
            { RiscvaRegisters.R31, new CPURegister(31, 32, isGeneral: true, isReadonly: false, aliases: new [] { "R31" }) },
            { RiscvaRegisters.PC, new CPURegister(32, 32, isGeneral: true, isReadonly: false, aliases: new [] { "PC" }) },
        };
    }

    public enum RiscvaRegisters
    {
        R0 = 0,
        R1 = 1,
        R2 = 2,
        R3 = 3,
        R4 = 4,
        R5 = 5,
        R6 = 6,
        R7 = 7,
        R8 = 8,
        R9 = 9,
        R10 = 10,
        R11 = 11,
        R12 = 12,
        R13 = 13,
        R14 = 14,
        R15 = 15,
        R16 = 16,
        R17 = 17,
        R18 = 18,
        R19 = 19,
        R20 = 20,
        R21 = 21,
        R22 = 22,
        R23 = 23,
        R24 = 24,
        R25 = 25,
        R26 = 26,
        R27 = 27,
        R28 = 28,
        R29 = 29,
        R30 = 30,
        R31 = 31,
        PC = 32,
    }
}
