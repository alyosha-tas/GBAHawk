#pragma once

#include <cstdint>
#include <iomanip>
#include <string>

#include "Memory.h"
#include "GBC_System.h"
#include "../Common/GB_Mappers/Mappers.h"

/*
	$FFFF          Interrupt Enable Flag
	$FF80-$FFFE    Zero Page - 127 bytes
	$FF00-$FF7F    Hardware I/O Registers
	$FEA0-$FEFF    Unusable Memory
	$FE00-$FE9F    OAM - Object Attribute Memory
	$E000-$FDFF    Echo RAM - Reserved, Do Not Use
	$D000-$DFFF    Internal RAM - Bank 1-7 (switchable - CGBC only)
	$C000-$CFFF    Internal RAM - Bank 0 (fixed)
	$A000-$BFFF    Cartridge RAM (If Available)
	$9C00-$9FFF    BG Map Data 2
	$9800-$9BFF    BG Map Data 1
	$8000-$97FF    Character RAM
	$4000-$7FFF    Cartridge ROM - Switchable Banks 1-xx
	$0150-$3FFF    Cartridge ROM - Bank 0 (fixed)
	$0100-$014F    Cartridge Header Area
	$0000-$00FF    Restart and Interrupt Vectors
*/

// On GBC, there are 3 busses: RAM, ROM, VRAM
// but the isolation isn't complete, and accessing the RAM produces glitchy behavior in some circumstances.
// see bully.gb and ctf.gb

namespace GBCHawk
{
	#pragma region Memory Map

	uint8_t GBC_System::Read_Memory(uint16_t addr)
	{
		addr_access = addr;

		if (dma_Bus_Control)
		{

			if (addr < 0x8000)
			{
				if ((dma_Addr < 0x80) || ((dma_Addr >= 0xA0) && (dma_Addr < 0xC0)))
				{
					return dma_Byte;
				}

				// pass through
			}
			else if (addr < 0xA000)
			{
				if ((dma_Addr >= 0x80) && (dma_Addr < 0xA0))
				{
					return dma_Byte;
				}

				// pass through
			}
			else if (addr < 0xC000)
			{
				if ((dma_Addr < 0x80) || ((dma_Addr >= 0xA0) && (dma_Addr < 0xC0)))
				{
					return dma_Byte;
				}

				// pass through
			}
			else if (addr < 0xFE00)
			{
				if (dma_Addr >= 0xC0)
				{
					return dma_Byte;
				}
				else if ((dma_Addr < 0x80) || (dma_Addr >= 0xA0))
				{
					// glitchy address access
					addr = ((dma_Addr << 8) & 0x1000) | (addr & 0xFFF) | 0xC000;
				}

				// pass through
			}
			else if (addr >= 0xFE00 && addr < 0xFF00)
			{
				// needs more testing
				if (addr < 0xFEA0)
				{
					if (dma_OAM_Access)
					{
						return OAM[addr - 0xFE00];
					}
					else
					{
						return 0xFF;
					}
				}

				return dma_Byte;
			}

			// other addresses behave as normal, pass through
			// The game GOAL! Requires Hardware Regs to be accessible
		}

		if (addr < 0x8000)
		{
			if (addr >= 0x900)
			{
				bus_value = mapper_pntr->ReadMemoryLow(addr);
				bus_access_time = Cycle_Count;
				return bus_value;
			}

			if (addr < 0x100)
			{
				// return Either BIOS ROM or Game ROM
				if ((GBC_bios_register & 0x1) == 0)
				{
					return BIOS[addr]; // Return BIOS
				}

				bus_value = mapper_pntr->ReadMemoryLow(addr);
				bus_access_time = Cycle_Count;
				return bus_value;
			}

			if (addr >= 0x200)
			{
				// return Either BIOS ROM or Game ROM
				if ((GBC_bios_register & 0x1) == 0)
				{
					return BIOS[addr]; // Return BIOS
				}

				bus_value = mapper_pntr->ReadMemoryLow(addr);
				bus_access_time = Cycle_Count;
				return bus_value;
			}

			bus_value = mapper_pntr->ReadMemoryLow(addr);
			bus_access_time = Cycle_Count;
			return bus_value;
		}

		if (addr < 0xA000)
		{
			if (VRAM_access_read)
			{
				return VRAM[VRAM_Bank * 0x2000 + (addr - 0x8000)];
			}

			if (!HDMA_Transfer)
			{
				if (pixel_counter == 160)
				{
					/*
					Console.WriteLine("VRAM Glitch " + cpu.TotalExecutedCycles + " " + bus_address + " " +
						VRAM[bus_address] + " " + read_case_prev + " " + (internal_cycle & 1) + " " +
						(VRAM_Bank * 0x2000 + (addr - 0x8000)) + " " + VRAM[VRAM_Bank * 0x2000 + (addr - 0x8000)]);					
					*/

					// TODO: This is a complicated case because the PPU is accessing 2 areas of VRAM at the same time.
					if ((read_case_prev == 0) || (read_case_prev == 4))
					{
						if ((VRAM_Bank * 0x2000 + (addr - 0x8000)) < 0x3800)
						{
							return VRAM[VRAM_Bank * 0x2000 + (addr - 0x8000)];
						}
						return VRAM[bus_address];
					}

					// TODO: What is returned when the ppu isn't accessing VRAM?
					//if ((read_case_prev == 3) || (read_case_prev == 7))
					//{
					//	return VRAM[VRAM_Bank * 0x2000 + (addr - 0x8000)];
					//}
					return VRAM[bus_address];
				}
				return 0xFF;
			}
			else
			{
				return 0xFF;
			}
		}

		if (addr < 0xC000)
		{
			bus_value = mapper_pntr->ReadMemoryHigh(addr);
			bus_access_time = Cycle_Count;
			return bus_value;
		}

		if (addr < 0xFE00)
		{
			addr = (uint16_t)(RAM_Bank * (addr & 0x1000) + (addr & 0xFFF));
			return RAM[addr];
		}

		if (addr < 0xFF00)
		{
			if (addr < 0xFEA0)
			{
				if (OAM_access_read)
				{
					return OAM[addr - 0xFE00];
				}

				return 0xFF;
			}

			// unmapped memory, return depends on console and rendering
			if (Is_GBC_GBA)
			{
				// in GBA mode, it returns a reflection of the address somehow
				if (OAM_access_read)
				{
					return (uint8_t)((addr & 0xF0) | ((addr & 0xF0) >> 4));
				}

				return 0xFF;
			}
			else
			{
				// otherwise the return value is revision dependent. Assume CGB-E is same as GBA mode consoles for now
				if (OAM_access_read)
				{
					return (uint8_t)((addr & 0xF0) | ((addr & 0xF0) >> 4));
				}

				return 0xFF;
			}
		}

		if (addr < 0xFF80)
		{
			return Read_Registers(addr);
		}

		if (addr < 0xFFFF)
		{
			//if (ZP_RAM_read[addr - 0xFF80] == 0) { Console.WriteLine("ZP: " + (addr - 0xFF80) + " " + cpu.TotalExecutedCycles); }
			return ZP_RAM[addr - 0xFF80];
		}

		return Read_Registers(addr);
	}

	void GBC_System::Write_Memory(uint16_t addr, uint8_t value)
	{
		addr_access = addr;

		if (dma_Bus_Control)
		{
			if (addr < 0x8000)
			{
				if ((dma_Addr < 0x80) || ((dma_Addr >= 0xA0) && (dma_Addr < 0xC0)))
				{
					// write blocked
					return;
				}
			}
			else if (addr < 0xA000)
			{
				if ((dma_Addr >= 0x80) && (dma_Addr < 0xA0))
				{
					// write blocked
					return;
				}
			}
			else if (addr < 0xC000)
			{
				if ((dma_Addr < 0x80) || ((dma_Addr >= 0xA0) && (dma_Addr < 0xC0)))
				{
					return;
				}

				// pass through
			}
			else if (addr < 0xFE00)
			{
				if (dma_Addr >= 0xC0)
				{
					// write blocked
					return;
				}
				else if ((dma_Addr < 0x80) || (dma_Addr >= 0xA0))
				{
					// glitchy address access
					addr = ((dma_Addr << 8) & 0x1000) | (addr & 0xFFF) | 0xC000;
				}
			}
			else if (addr >= 0xFE00 && addr < 0xFEA0)
			{
				if (dma_OAM_Access) { OAM[addr - 0xFE00] = value; }

				return;
			}

			// other addresses behave as normal, pass through
			// The game GOAL! Requires Hardware Regs to be accessible
		}

		// Writes are more likely from the top down
		if (addr >= 0xFF00)
		{
			if (addr < 0xFF80)
			{
				Write_Registers(addr, value);
			}
			else if (addr < 0xFFFF)
			{
				//ZP_RAM_read[addr - 0xFF80] = 1;
				ZP_RAM[addr - 0xFF80] = value;
			}
			else
			{
				Write_Registers(addr, value);
			}
		}
		else if (addr >= 0xFE00)
		{
			if (addr < 0xFEA0)
			{
				if (OAM_access_write) { OAM[addr - 0xFE00] = value; }
			}
			// unmapped memory writes depend on console		
			else
			{
				if (Is_GBC_GBA)
				{
					// in GBA mode, writes have no effect as far as tested, might need more thorough tests
				}
				else
				{
					// otherwise it's revision dependent. Assume CGB-E is same as GBA mode consoles for now
				}
			}
		}
		else if (addr >= 0xC000)
		{
			addr = (uint16_t)(RAM_Bank * (addr & 0x1000) + (addr & 0xFFF));
			//RAM_read[addr] = 1;
			RAM[addr] = value;
		}
		else if (addr >= 0xA000)
		{
			bus_value = value;
			bus_access_time = Cycle_Count;
			mapper_pntr->WriteMemory(addr, value);
		}
		else if (addr >= 0x8000)
		{
			if (VRAM_access_write)
			{
				VRAM[(VRAM_Bank * 0x2000) + (addr - 0x8000)] = value;
			}
		}
		else
		{
			if (addr >= 0x900)
			{
				bus_value = value;
				bus_access_time = Cycle_Count;
				mapper_pntr->WriteMemory(addr, value);
			}
			else
			{
				if (addr < 0x100)
				{
					if ((GBC_bios_register & 0x1) == 0)
					{
						// No Writing to BIOS
					}
					else
					{
						bus_value = value;
						bus_access_time = Cycle_Count;
						mapper_pntr->WriteMemory(addr, value);
					}
				}
				else if (addr >= 0x200)
				{
					if ((GBC_bios_register & 0x1) == 0)
					{
						// No Writing to BIOS
					}
					else
					{
						bus_value = value;
						bus_access_time = Cycle_Count;
						mapper_pntr->WriteMemory(addr, value);
					}
				}
				else
				{
					bus_value = value;
					bus_access_time = Cycle_Count;
					mapper_pntr->WriteMemory(addr, value);
				}
			}
		}
	}

	uint8_t GBC_System::Peek_Memory(uint16_t addr)
	{
		if (dma_Bus_Control)
		{
			if (addr < 0x8000)
			{
				if ((dma_Addr < 0x80) || ((dma_Addr >= 0xA0) && (dma_Addr < 0xC0)))
				{
					return dma_Byte;
				}

				// pass through
			}
			else if (addr < 0xA000)
			{
				if ((dma_Addr >= 0x80) && (dma_Addr < 0xA0))
				{
					return dma_Byte;
				}

				// pass through
			}
			else if (addr < 0xC000)
			{
				if ((dma_Addr < 0x80) || ((dma_Addr >= 0xA0) && (dma_Addr < 0xC0)))
				{
					return dma_Byte;
				}

				// pass through
			}
			else if (addr < 0xFE00)
			{
				if (dma_Addr >= 0xC0)
				{
					return dma_Byte;
				}
				else if ((dma_Addr < 0x80) || (dma_Addr >= 0xA0))
				{
					// glitchy address access
					addr = ((dma_Addr << 8) & 0x1000) | (addr & 0xFFF) | 0xC000;
				}

				// pass through
			}
			else if (addr >= 0xFE00 && addr < 0xFF00)
			{
				// needs more testing
				if (addr < 0xFEA0)
				{
					if (dma_OAM_Access)
					{
						return OAM[addr - 0xFE00];
					}
					else
					{
						return 0xFF;
					}
				}

				return dma_Byte;
			}

			// other addresses behave as normal, pass through
			// The game GOAL! Requires Hardware Regs to be accessible
		}

		if (addr < 0x8000)
		{
			if (addr >= 0x900)
			{
				return mapper_pntr->PeekMemoryLow(addr);
			}

			if (addr < 0x100)
			{
				// return Either BIOS ROM or Game ROM
				if ((GBC_bios_register & 0x1) == 0)
				{
					return BIOS[addr]; // Return BIOS
				}

				return mapper_pntr->PeekMemoryLow(addr);
			}

			if (addr >= 0x200)
			{
				// return Either BIOS ROM or Game ROM
				if ((GBC_bios_register & 0x1) == 0)
				{
					return BIOS[addr]; // Return BIOS
				}

				return mapper_pntr->PeekMemoryLow(addr);
			}

			return mapper_pntr->PeekMemoryLow(addr);
		}

		if (addr < 0xA000)
		{
			if (VRAM_access_read)
			{
				return VRAM[(VRAM_Bank * 0x2000) + (addr - 0x8000)];
			}

			return 0xFF;
		}

		if (addr < 0xC000)
		{
			return mapper_pntr->PeekMemoryHigh(addr);
		}

		if (addr < 0xFE00)
		{
			addr = (uint16_t)(RAM_Bank * (addr & 0x1000) + (addr & 0xFFF));
			return RAM[addr];
		}

		if (addr < 0xFF00)
		{
			if (addr < 0xFEA0)
			{
				if (OAM_access_read)
				{
					return OAM[addr - 0xFE00];
				}

				return 0xFF;
			}

			// unmapped memory, return depends on console and rendering
			if (Is_GBC_GBA)
			{
				// in GBCA mode, it returns a reflection of the address somehow
				if (OAM_access_read)
				{
					return (uint8_t)((addr & 0xF0) | ((addr & 0xF0) >> 4));
				}

				return 0xFF;
			}
			else
			{
				// otherwise the return value is revision dependent. Assume CGBC-E is same as GBCA mode consoles for now
				if (OAM_access_read)
				{
					return (uint8_t)((addr & 0xF0) | ((addr & 0xF0) >> 4));
				}

				return 0xFF;
			}
		}

		if (addr < 0xFF80)
		{
			return Read_Registers(addr);
		}

		if (addr < 0xFFFF)
		{
			return ZP_RAM[addr - 0xFF80];
		}

		return Read_Registers(addr);
	}

	int8_t GBC_System::Peek_Memory_Signed(uint16_t addr)
	{
		return (int8_t)Peek_Memory(addr);
	}

	uint16_t GBC_System::Peek_Memory_16(uint16_t addr)
	{
		return (uint16_t)(Peek_Memory(addr) | (Peek_Memory((uint16_t)(addr + 1)) << 8));
	}

	#pragma endregion
}