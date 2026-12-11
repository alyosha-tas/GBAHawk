#pragma once

#include <cstdint>
#include <iomanip>
#include <string>

#include "GBA_System.h"

namespace GBAHawk
{
	void GBA_System::cpu_Reset()
	{
		for (int i = 0; i < 16; i++) { cpu_Regs_To_Access[i] = 0; }

		cpu_Fetch_Cnt = cpu_Fetch_Wait = 0;

		cpu_Multi_List_Ptr = cpu_Multi_List_Size = cpu_Temp_Reg_Ptr = cpu_Base_Reg = cpu_Base_Reg_2 = 0;

		cpu_ALU_Reg_Dest = cpu_ALU_Reg_Src = 0;

		cpu_Mul_Cycles = cpu_Mul_Cycles_Cnt = 0;

		cpu_Temp_Reg = cpu_Temp_Addr = cpu_Temp_Data = cpu_Temp_Mode = cpu_Bit_To_Check = 0;

		cpu_Write_Back_Addr = cpu_Addr_Offset = cpu_Last_Bus_Value = 0;
		
		cpu_IWRAM_Last_Bus_Value = cpu_OAM_Last_Bus_Value = 0;

		cpu_ALU_Temp_Val = cpu_ALU_Temp_S_Val = cpu_ALU_Shift_Carry = 0;

		cpu_Thumb_Mode = false; // Reset is exitted in ARM mode

		cpu_Instr_Type = cpu_Internal_Reset_1; // 2 internal cycles pass after rest before instruction fetching begins

		cpu_Exception_Type = cpu_Next_Load_Store_Type = 0;

		ResetRegisters();

		FrameCycle = 0;

		cpu_Seq_Access = cpu_IRQ_Input = cpu_IRQ_Input_Use = cpu_Is_Paused = false;

		cpu_No_IRQ_Clock = cpu_Restore_IRQ_Clock = false;

		cpu_Next_IRQ_Input = cpu_Next_IRQ_Input_2 = cpu_Next_IRQ_Input_3 = false;

		cpu_LS_Is_Load = cpu_LS_First_Access = cpu_Invalidate_Pipeline = false;

		cpu_Overwrite_Base_Reg = cpu_Multi_Before = cpu_Multi_Inc = cpu_Multi_S_Bit = cpu_Multi_Swap = false;

		cpu_ALU_S_Bit = cpu_Sign_Extend_Load = cpu_Dest_Is_R15 = false;

		cpu_Swap_Store = cpu_Swap_Lock = cpu_Clear_Pipeline = cpu_Special_Inc = false;

		cpu_FlagI_Old = cpu_LDM_Glitch_Mode = cpu_LDM_Glitch_Store = false;

		stopped = false;

		cpu_Trigger_Unhalt = cpu_Trigger_Unhalt_2 = cpu_Trigger_Unhalt_3 = cpu_Trigger_Unhalt_4 = false;
	}

	void GBA_System::cpu_Decode_ARM()
	{
		if (TraceCallback) TraceCallback(0);

		// local variables not stated (evaluated each time)
		int ofst = 0;
		bool Use_Reg_15 = false;
		uint32_t byte_mask = 0;
		uint32_t total_mask = 0;

		// assuming condition check will fail
		cpu_Instr_Type = cpu_Internal_And_Prefetch_ARM;

		if (cpu_ARM_Condition_Check())
		{
			switch ((cpu_Instr_ARM_2 >> 25) & 7)
			{
				case 0:
					if ((cpu_Instr_ARM_2 & 0x90) == 0x90)
					{
						// miscellaneous
						if (((cpu_Instr_ARM_2 & 0xF0) == 0x90))
						{
							cpu_Mul_Swap_Decode_ARM();
						}
						else
						{
							// halfword or byte transfers
							cpu_Instr_Type = cpu_Prefetch_And_Load_Store_ARM;

							switch ((cpu_Instr_ARM_2 >> 5) & 0x3)
							{
								// 0 case is not a load store instruction
								case 0x1:
									// Unsigned halfword
									cpu_Next_Load_Store_Type = cpu_Load_Store_Half_ARM;
									cpu_Sign_Extend_Load = false;
									break;

								case 0x2:
									// Signed Byte
									cpu_Next_Load_Store_Type = cpu_Load_Store_Byte_ARM;
									cpu_Sign_Extend_Load = true;
									break;
								case 0x3:
									// Signed halfword
									cpu_Next_Load_Store_Type = cpu_Load_Store_Half_ARM;
									cpu_Sign_Extend_Load = true;
									break;
							}

							if ((cpu_Instr_ARM_2 & 0x00400000) == 0x00400000)
							{
								cpu_Addr_Offset = ((cpu_Instr_ARM_2 >> 4) & 0xF0) | (cpu_Instr_ARM_2 & 0xF);
							}
							else
							{
								cpu_Addr_Offset = cpu_Regs[cpu_Instr_ARM_2 & 0xF];
							}

							cpu_LS_Is_Load = (cpu_Instr_ARM_2 & 0x100000) == 0x100000;

							cpu_Base_Reg = (uint32_t)((cpu_Instr_ARM_2 >> 16) & 0xF);

							cpu_Temp_Reg_Ptr = (uint32_t)((cpu_Instr_ARM_2 >> 12) & 0xF);

							cpu_Overwrite_Base_Reg = false;

							if ((cpu_Instr_ARM_2 & 0x1000000) == 0x1000000)
							{
								// increment first
								if ((cpu_Instr_ARM_2 & 0x800000) == 0x800000)
								{
									cpu_Temp_Addr = (uint32_t)(cpu_Regs[cpu_Base_Reg] + cpu_Addr_Offset);
								}
								else
								{
									cpu_Temp_Addr = (uint32_t)(cpu_Regs[cpu_Base_Reg] - cpu_Addr_Offset);
								}

								if ((cpu_Instr_ARM_2 & 0x200000) == 0x200000)
								{
									// write back, but don't write back a loaded register
									cpu_Overwrite_Base_Reg = !cpu_LS_Is_Load || (cpu_Base_Reg != cpu_Temp_Reg_Ptr);

									cpu_Write_Back_Addr = cpu_Temp_Addr;
								}
							}
							else
							{
								// increment last
								cpu_Temp_Addr = cpu_Regs[cpu_Base_Reg];

								// write back, but don't write back a loaded register
								cpu_Overwrite_Base_Reg = !cpu_LS_Is_Load || (cpu_Base_Reg != cpu_Temp_Reg_Ptr);

								if ((cpu_Instr_ARM_2 & 0x800000) == 0x800000)
								{
									cpu_Write_Back_Addr = (uint32_t)(cpu_Temp_Addr + cpu_Addr_Offset);
								}
								else
								{
									cpu_Write_Back_Addr = (uint32_t)(cpu_Temp_Addr - cpu_Addr_Offset);
								}
							}

							// use incremented address
							//if (cpu_Base_Reg == 15) { cpu_Write_Back_Addr += 4; }
						}
					}
					else
					{
						// ALU ops
						cpu_ALU_S_Bit = (cpu_Instr_ARM_2 & 0x100000) == 0x100000;

						cpu_ALU_Reg_Dest = (uint32_t)((cpu_Instr_ARM_2 >> 12) & 0xF);

						cpu_ALU_Reg_Src = (uint32_t)((cpu_Instr_ARM_2 >> 16) & 0xF);
						cpu_Temp_Reg = cpu_Regs[cpu_ALU_Reg_Src];

						// slightly different code path for R15 as destination, since it's closer to a branch
						if (cpu_ALU_Reg_Dest == 15)
						{
							cpu_Dest_Is_R15 = true;
							cpu_ALU_Reg_Dest = 18;
							cpu_Regs[18] = cpu_Regs[15];
						}
						else
						{
							cpu_Dest_Is_R15 = false;
						}

						switch ((cpu_Instr_ARM_2 >> 21) & 0xF)
						{
							case 0x0: cpu_Exec_ARM = cpu_ARM_AND; cpu_Clear_Pipeline = true; break;
							case 0x1: cpu_Exec_ARM = cpu_ARM_EOR; cpu_Clear_Pipeline = true; break;
							case 0x2: cpu_Exec_ARM = cpu_ARM_SUB; cpu_Clear_Pipeline = true; break;
							case 0x3: cpu_Exec_ARM = cpu_ARM_RSB; cpu_Clear_Pipeline = true; break;
							case 0x4: cpu_Exec_ARM = cpu_ARM_ADD; cpu_Clear_Pipeline = true; break;
							case 0x5: cpu_Exec_ARM = cpu_ARM_ADC; cpu_Clear_Pipeline = true; break;
							case 0x6: cpu_Exec_ARM = cpu_ARM_SBC; cpu_Clear_Pipeline = true; break;
							case 0x7: cpu_Exec_ARM = cpu_ARM_RSC; cpu_Clear_Pipeline = true; break;
							case 0x8: cpu_Exec_ARM = cpu_ARM_TST; cpu_Clear_Pipeline = false; break;
							case 0x9: cpu_Exec_ARM = cpu_ARM_TEQ; cpu_Clear_Pipeline = false; break;
							case 0xA: cpu_Exec_ARM = cpu_ARM_CMP; cpu_Clear_Pipeline = false; break;
							case 0xB: cpu_Exec_ARM = cpu_ARM_CMN; cpu_Clear_Pipeline = false; break;
							case 0xC: cpu_Exec_ARM = cpu_ARM_ORR; cpu_Clear_Pipeline = true; break;
							case 0xD: cpu_Exec_ARM = cpu_ARM_MOV; cpu_Clear_Pipeline = true; break;
							case 0xE: cpu_Exec_ARM = cpu_ARM_BIC; cpu_Clear_Pipeline = true; break;
							case 0xF: cpu_Exec_ARM = cpu_ARM_MVN; cpu_Clear_Pipeline = true; break;
						}

						// even TST / TEQ / CMP / CMN take the branch path, but don't reset the pipeline
						cpu_Instr_Type = cpu_Dest_Is_R15 ? cpu_Internal_And_Branch_2_ARM : cpu_Internal_And_Prefetch_ARM;

						bool is_RRX = false;

						cpu_ALU_Long_Result = cpu_Regs[cpu_Instr_ARM_2 & 0xF];

						if ((cpu_Instr_ARM_2 & 0x10) != 0x0)
						{
							// if the pc is the shifted value or operand, and its a register shift, it is the incremented value that is used
							if ((cpu_Instr_ARM_2 & 0xF) == 15)
							{
								cpu_ALU_Long_Result += 4; cpu_ALU_Long_Result &= cpu_Cast_Int;
							}

							if (cpu_ALU_Reg_Src == 15)
							{
								cpu_Temp_Reg += 4;
							}

							// register shifts take an extra cycle
							if (cpu_Instr_Type == cpu_Internal_And_Prefetch_ARM) { cpu_Instr_Type = cpu_Internal_And_Prefetch_2_ARM; }
							else if (cpu_Instr_Type == cpu_Internal_And_Branch_2_ARM) { cpu_Instr_Type = cpu_Internal_And_Branch_3_ARM; }
						}

						cpu_ALU_Shift_Carry = (uint32_t)(cpu_FlagCget() ? 1 : 0);

						switch ((cpu_Instr_ARM_2 >> 5) & 3)
						{
							case 0:         // LSL
								// calculate immedaite value
								if ((cpu_Instr_ARM_2 & 0x10) == 0x0)
								{
									// immediate shift
									cpu_Shift_Imm = (uint32_t)((cpu_Instr_ARM_2 >> 7) & 0x1F);
								}
								else
								{
									// register shift
									cpu_Shift_Imm = (uint32_t)(cpu_Regs[(cpu_Instr_ARM_2 >> 8) & 0xF] & 0xFF);
								}

								cpu_ALU_Long_Result = cpu_ALU_Long_Result << cpu_Shift_Imm;

								if (cpu_Shift_Imm != 0)
								{
									cpu_ALU_Shift_Carry = (uint32_t)((cpu_ALU_Long_Result & cpu_Carry_Compare) == cpu_Carry_Compare ? 1 : 0);
								}
								break;

							case 1:         // LSR
								// calculate immedaite value
								if ((cpu_Instr_ARM_2 & 0x10) == 0x0)
								{
									// immediate shift
									cpu_Shift_Imm = (uint32_t)((cpu_Instr_ARM_2 >> 7) & 0x1F);

									if (cpu_Shift_Imm == 0) { cpu_Shift_Imm = 32; }
								}
								else
								{
									// register shift
									cpu_Shift_Imm = (uint32_t)(cpu_Regs[(cpu_Instr_ARM_2 >> 8) & 0xF] & 0xFF);
								}

								if (cpu_Shift_Imm != 0)
								{
									cpu_ALU_Shift_Carry = (uint32_t)((cpu_ALU_Long_Result >> (cpu_Shift_Imm - 1)) & 1);
									cpu_ALU_Long_Result = cpu_ALU_Long_Result >> cpu_Shift_Imm;
								}
								break;

							case 2:         // ASR
								// calculate immediate value
								if ((cpu_Instr_ARM_2 & 0x10) == 0x0)
								{
									// immediate shift
									cpu_Shift_Imm = (uint32_t)((cpu_Instr_ARM_2 >> 7) & 0x1F);

									if (cpu_Shift_Imm == 0) { cpu_Shift_Imm = 32; }
								}
								else
								{
									// register shift
									cpu_Shift_Imm = (uint32_t)(cpu_Regs[(cpu_Instr_ARM_2 >> 8) & 0xF] & 0xFF);
								}

								cpu_ALU_Temp_S_Val = (uint32_t)(cpu_ALU_Long_Result & cpu_Neg_Compare);

								for (int i = 1; i <= cpu_Shift_Imm; i++)
								{
									cpu_ALU_Shift_Carry = (uint32_t)(cpu_ALU_Long_Result & 1);
									cpu_ALU_Long_Result = (cpu_ALU_Long_Result >> 1);
									cpu_ALU_Long_Result |= cpu_ALU_Temp_S_Val;
								}
								break;

							case 3:         // RRX
								// calculate immedaite value
								if ((cpu_Instr_ARM_2 & 0x10) == 0x0)
								{
									// immediate shift
									cpu_Shift_Imm = (uint32_t)((cpu_Instr_ARM_2 >> 7) & 0x1F);

									if (cpu_Shift_Imm == 0) { is_RRX = true; }
								}
								else
								{
									// register shift
									cpu_Shift_Imm = (uint32_t)(cpu_Regs[(cpu_Instr_ARM_2 >> 8) & 0xF] & 0xFF);
								}

								if (is_RRX)
								{
									cpu_ALU_Shift_Carry = (uint32_t)(cpu_ALU_Long_Result & 1);
									cpu_ALU_Long_Result = (cpu_ALU_Long_Result >> 1);
									cpu_ALU_Long_Result |= cpu_FlagCget() ? 0x80000000 : 0;
								}
								else
								{
									for (int i = 1; i <= cpu_Shift_Imm; i++)
									{
										cpu_ALU_Shift_Carry = (uint32_t)(cpu_ALU_Long_Result & 1);
										cpu_ALU_Long_Result = (cpu_ALU_Long_Result >> 1);
										cpu_ALU_Long_Result |= (cpu_ALU_Shift_Carry << 31);
									}
								}
								break;
						}

						cpu_ALU_Temp_Val = (uint32_t)cpu_ALU_Long_Result;

						// overwrite certain instructions
						if (!cpu_ALU_S_Bit)
						{
							if (((cpu_Instr_ARM_2 >> 21) & 0xC) == 8)
							{
								// Bit 4 always chooses Bx
								if ((cpu_Instr_ARM_2 & 0x10) == 0x10)
								{
									// Branch and exchange
									cpu_Instr_Type = cpu_Prefetch_And_Branch_Ex_ARM;

									cpu_Base_Reg = (uint32_t)(cpu_Instr_ARM_2 & 0xF);

									cpu_Base_Reg_2 = (uint32_t)((cpu_Instr_ARM_2 >> 12) & 0xF);

									cpu_Temp_Reg = cpu_Regs[cpu_Base_Reg];

									return; // avoid jumping to ALU code
								}

								if (((cpu_Instr_ARM_2 >> 21) & 1) == 1)
								{
									cpu_Instr_Type = cpu_Internal_And_Prefetch_3_ARM;
									cpu_Exec_ARM = cpu_ARM_MSR;
								}
								else
								{
									cpu_Instr_Type = cpu_Internal_And_Prefetch_ARM;
									cpu_Exec_ARM = cpu_ARM_MRS;
								}
							}
						}

						cpu_Execute_Internal_Only_ARM();
					}
					break;

				case 1:
					// ALU ops
					cpu_ALU_S_Bit = (cpu_Instr_ARM_2 & 0x100000) == 0x100000;

					cpu_ALU_Reg_Dest = (uint32_t)((cpu_Instr_ARM_2 >> 12) & 0xF);

					cpu_ALU_Reg_Src = (uint32_t)((cpu_Instr_ARM_2 >> 16) & 0xF);
					cpu_Temp_Reg = cpu_Regs[cpu_ALU_Reg_Src];

					// slightly different code path for R15 as destination, since it's closer to a branch
					if (cpu_ALU_Reg_Dest == 15)
					{
						cpu_Dest_Is_R15 = true;
						cpu_ALU_Reg_Dest = 18;
						cpu_Regs[18] = cpu_Regs[15];
					}
					else
					{
						cpu_Dest_Is_R15 = false;
					}

					switch ((cpu_Instr_ARM_2 >> 21) & 0xF)
					{
						case 0x0: cpu_Exec_ARM = cpu_ARM_AND; cpu_Clear_Pipeline = true; break;
						case 0x1: cpu_Exec_ARM = cpu_ARM_EOR; cpu_Clear_Pipeline = true; break;
						case 0x2: cpu_Exec_ARM = cpu_ARM_SUB; cpu_Clear_Pipeline = true; break;
						case 0x3: cpu_Exec_ARM = cpu_ARM_RSB; cpu_Clear_Pipeline = true; break;
						case 0x4: cpu_Exec_ARM = cpu_ARM_ADD; cpu_Clear_Pipeline = true; break;
						case 0x5: cpu_Exec_ARM = cpu_ARM_ADC; cpu_Clear_Pipeline = true; break;
						case 0x6: cpu_Exec_ARM = cpu_ARM_SBC; cpu_Clear_Pipeline = true; break;
						case 0x7: cpu_Exec_ARM = cpu_ARM_RSC; cpu_Clear_Pipeline = true; break;
						case 0x8: cpu_Exec_ARM = cpu_ARM_TST; cpu_Clear_Pipeline = false; break;
						case 0x9: cpu_Exec_ARM = cpu_ARM_TEQ; cpu_Clear_Pipeline = false; break;
						case 0xA: cpu_Exec_ARM = cpu_ARM_CMP; cpu_Clear_Pipeline = false; break;
						case 0xB: cpu_Exec_ARM = cpu_ARM_CMN; cpu_Clear_Pipeline = false; break;
						case 0xC: cpu_Exec_ARM = cpu_ARM_ORR; cpu_Clear_Pipeline = true; break;
						case 0xD: cpu_Exec_ARM = cpu_ARM_MOV; cpu_Clear_Pipeline = true; break;
						case 0xE: cpu_Exec_ARM = cpu_ARM_BIC; cpu_Clear_Pipeline = true; break;
						case 0xF: cpu_Exec_ARM = cpu_ARM_MVN; cpu_Clear_Pipeline = true; break;
					}

					// even TST / TEQ / CMP / CMN take the branch path, but don't reset the pipeline
					cpu_Instr_Type = cpu_Dest_Is_R15 ? cpu_Internal_And_Branch_2_ARM : cpu_Internal_And_Prefetch_ARM;

					// calculate immedaite value
					cpu_ALU_Temp_Val = cpu_Instr_ARM_2 & 0xFF;

					cpu_ALU_Shift_Carry = (uint32_t)(cpu_FlagCget() ? 1 : 0);

					// Note: the shift val is multiplied by 2 (so only shift by 7 below)
					for (int i = 1; i <= ((cpu_Instr_ARM_2 >> 7) & 0x1E); i++)
					{
						cpu_ALU_Shift_Carry = cpu_ALU_Temp_Val & 1;
						cpu_ALU_Temp_Val = (cpu_ALU_Temp_Val >> 1) | (cpu_ALU_Shift_Carry << 31);
					}

					// overwrite certain instructions
					if (!cpu_ALU_S_Bit)
					{
						switch ((cpu_Instr_ARM_2 >> 21) & 0xF)
						{
							case 0x8:
								// Gltiched version of MSR
								cpu_Instr_Type = cpu_Internal_And_Prefetch_ARM;
								cpu_Exec_ARM = cpu_ARM_MSR_Glitchy;
								break;
							case 0x9:
								cpu_Instr_Type = cpu_Internal_And_Prefetch_3_ARM;
								cpu_Exec_ARM = cpu_ARM_MSR;
								break;
							case 0xA:
								// Gltiched version of MSR
								cpu_Instr_Type = cpu_Internal_And_Prefetch_ARM;
								cpu_Exec_ARM = cpu_ARM_MSR_Glitchy;
								break;
							case 0xB:
								cpu_Instr_Type = cpu_Internal_And_Prefetch_3_ARM;
								cpu_Exec_ARM = cpu_ARM_MSR;
								break;
						}
					}

					cpu_Execute_Internal_Only_ARM();
					break;

				case 2:
					// load / store immediate offset
					cpu_Instr_Type = cpu_Prefetch_And_Load_Store_ARM;

					if ((cpu_Instr_ARM_2 & 0x400000) == 0x400000)
					{
						cpu_Next_Load_Store_Type = cpu_Load_Store_Byte_ARM;
						cpu_Sign_Extend_Load = false;
					}
					else
					{
						cpu_Next_Load_Store_Type = cpu_Load_Store_Word_ARM;
					}

					cpu_Addr_Offset = cpu_Instr_ARM_2 & 0xFFF;

					cpu_LS_Is_Load = (cpu_Instr_ARM_2 & 0x100000) == 0x100000;

					cpu_Base_Reg = (uint32_t)((cpu_Instr_ARM_2 >> 16) & 0xF);

					cpu_Temp_Reg_Ptr = (uint32_t)((cpu_Instr_ARM_2 >> 12) & 0xF);

					cpu_Overwrite_Base_Reg = false;

					if ((cpu_Instr_ARM_2 & 0x1000000) == 0x1000000)
					{
						// increment first
						if ((cpu_Instr_ARM_2 & 0x800000) == 0x800000)
						{
							cpu_Temp_Addr = (uint32_t)(cpu_Regs[cpu_Base_Reg] + cpu_Addr_Offset);
						}
						else
						{
							cpu_Temp_Addr = (uint32_t)(cpu_Regs[cpu_Base_Reg] - cpu_Addr_Offset);
						}

						if ((cpu_Instr_ARM_2 & 0x200000) == 0x200000)
						{
							// write back, but don't write back a loaded register
							cpu_Overwrite_Base_Reg = !cpu_LS_Is_Load || (cpu_Base_Reg != cpu_Temp_Reg_Ptr);

							cpu_Write_Back_Addr = cpu_Temp_Addr;
						}
					}
					else
					{
						// increment last
						cpu_Temp_Addr = cpu_Regs[cpu_Base_Reg];

						// write back, but don't write back a loaded register
						cpu_Overwrite_Base_Reg = !cpu_LS_Is_Load || (cpu_Base_Reg != cpu_Temp_Reg_Ptr);

						if ((cpu_Instr_ARM_2 & 0x800000) == 0x800000)
						{
							cpu_Write_Back_Addr = (uint32_t)(cpu_Temp_Addr + cpu_Addr_Offset);
						}
						else
						{
							cpu_Write_Back_Addr = (uint32_t)(cpu_Temp_Addr - cpu_Addr_Offset);
						}
					}

					// use incremented address
					//if (cpu_Base_Reg == 15) { cpu_Write_Back_Addr += 4; }
					break;

				case 3:
					if ((cpu_Instr_ARM_2 & 0x10) == 0)
					{
						// load / store register offset
						cpu_Instr_Type = cpu_Prefetch_And_Load_Store_ARM;

						if ((cpu_Instr_ARM_2 & 0x00400000) == 0x00400000)
						{
							cpu_Next_Load_Store_Type = cpu_Load_Store_Byte_ARM;
							cpu_Sign_Extend_Load = false;
						}
						else
						{
							cpu_Next_Load_Store_Type = cpu_Load_Store_Word_ARM;
						}

						cpu_LS_Is_Load = (cpu_Instr_ARM_2 & 0x100000) == 0x100000;

						cpu_Base_Reg = (uint32_t)((cpu_Instr_ARM_2 >> 16) & 0xF);

						cpu_Temp_Reg_Ptr = (uint32_t)((cpu_Instr_ARM_2 >> 12) & 0xF);

						cpu_Temp_Data = cpu_Regs[cpu_Instr_ARM_2 & 0xF];

						cpu_Shift_Imm = (uint32_t)((cpu_Instr_ARM_2 >> 7) & 0x1F);

						switch ((cpu_Instr_ARM_2 >> 5) & 3)
						{
							case 0:         // LSL
								cpu_Temp_Data = cpu_Temp_Data << cpu_Shift_Imm;
								break;

							case 1:			// LSR
								if (cpu_Shift_Imm == 0) { cpu_Temp_Data = 0; }
								else { cpu_Temp_Data = cpu_Temp_Data >> cpu_Shift_Imm; }
								break;

							case 2:         // ASR
								if (cpu_Shift_Imm == 0) { cpu_Shift_Imm = 32; }

								cpu_ALU_Temp_S_Val = cpu_Temp_Data & cpu_Neg_Compare;

								for (int i = 1; i <= cpu_Shift_Imm; i++)
								{
									cpu_Temp_Data = (cpu_Temp_Data >> 1);
									cpu_Temp_Data |= cpu_ALU_Temp_S_Val;
								}
								break;

							case 3:         // RRX
								if (cpu_Shift_Imm == 0)
								{
									cpu_Temp_Data = (cpu_Temp_Data >> 1);
									cpu_Temp_Data |= cpu_FlagCget() ? 0x80000000 : 0;
								}
								else
								{
									for (int i = 1; i <= cpu_Shift_Imm; i++)
									{
										cpu_ALU_Temp_S_Val = (uint32_t)(cpu_Temp_Data & 1);
										cpu_Temp_Data = (cpu_Temp_Data >> 1);
										cpu_Temp_Data |= (cpu_ALU_Temp_S_Val << 31);
									}
								}
								break;
						}

						cpu_Overwrite_Base_Reg = false;

						if ((cpu_Instr_ARM_2 & 0x1000000) == 0x1000000)
						{
							// increment first
							if ((cpu_Instr_ARM_2 & 0x800000) == 0x800000)
							{
								cpu_Temp_Addr = (uint32_t)(cpu_Regs[cpu_Base_Reg] + cpu_Temp_Data);
							}
							else
							{
								cpu_Temp_Addr = (uint32_t)(cpu_Regs[cpu_Base_Reg] - cpu_Temp_Data);
							}

							if ((cpu_Instr_ARM_2 & 0x200000) == 0x200000)
							{
								// write back, but don't write back a loaded register
								cpu_Overwrite_Base_Reg = !cpu_LS_Is_Load || (cpu_Base_Reg != cpu_Temp_Reg_Ptr);

								cpu_Write_Back_Addr = cpu_Temp_Addr;
							}
						}
						else
						{
							// increment last
							cpu_Temp_Addr = cpu_Regs[cpu_Base_Reg];

							// write back, but don't write back a loaded register
							cpu_Overwrite_Base_Reg = !cpu_LS_Is_Load || (cpu_Base_Reg != cpu_Temp_Reg_Ptr);

							if ((cpu_Instr_ARM_2 & 0x800000) == 0x800000)
							{
								cpu_Write_Back_Addr = (uint32_t)(cpu_Temp_Addr + cpu_Temp_Data);
							}
							else
							{
								cpu_Write_Back_Addr = (uint32_t)(cpu_Temp_Addr - cpu_Temp_Data);
							}
						}

						// use incremented address
						//if (cpu_Base_Reg == 15) { cpu_Write_Back_Addr += 4; }
					}
					else
					{
						// Undefined Opcode Exception
						cpu_Instr_Type = cpu_Prefetch_And_SWI_Undef;
						cpu_Exception_Type = cpu_Undef_Exc;
					}
					break;

				case 4:
					// block transfer
					cpu_Instr_Type = cpu_Prefetch_And_Load_Store_ARM;
					cpu_Next_Load_Store_Type = cpu_Multi_Load_Store_ARM;

					cpu_LS_Is_Load = (cpu_Instr_ARM_2 & 0x100000) == 0x100000;

					cpu_Base_Reg = (uint32_t)((cpu_Instr_ARM_2 >> 16) & 0xF);

					cpu_Temp_Addr = cpu_Regs[cpu_Base_Reg];

					cpu_LS_First_Access = true;

					cpu_Overwrite_Base_Reg = false;

					if ((cpu_Instr_ARM_2 & 0x200000) == 0x200000)
					{
						// The documentation gives this case as unpredictable for now copy Thumb logic
						cpu_Overwrite_Base_Reg = !cpu_LS_Is_Load || (((cpu_Instr_ARM_2 >> cpu_Base_Reg) & 1) == 0);
					}

					cpu_Multi_Before = (cpu_Instr_ARM_2 & 0x1000000) == 0x1000000;

					cpu_Multi_Inc = (cpu_Instr_ARM_2 & 0x800000) == 0x800000;

					// build list of registers to access
					cpu_Multi_List_Size = cpu_Multi_List_Ptr = 0;

					// need some special logic here, if the S bit is set, we swap out registers to user mode for the accesses
					// then swap back afterwards, but only if reg15 is not accessed in a load
					cpu_Multi_S_Bit = (cpu_Instr_ARM_2 & 0x400000) == 0x400000;
					cpu_Multi_Swap = false;

					for (int i = 0; i < 16; i++)
					{
						cpu_Regs_To_Access[cpu_Multi_List_Size] = i;
						cpu_Multi_List_Size += ((cpu_Instr_ARM_2 >> i) & 1);
					}

					if (((cpu_Instr_ARM_2 & 0x8000) != 0) && cpu_LS_Is_Load) { Use_Reg_15 = true; }

					cpu_Special_Inc = false;

					// No registers selected loads / stores R15 instead
					if (cpu_Multi_List_Size == 0)
					{
						cpu_Multi_List_Size = 1;
						cpu_Regs_To_Access[0] = 15;
						cpu_Special_Inc = true;
						Use_Reg_15 = true; // ?
					}

					// when decrementing, start address is at the bottom, (similar to a POP instruction)
					if (!cpu_Multi_Inc)
					{
						cpu_Temp_Addr -= (uint32_t)((cpu_Multi_List_Size - 1) * 4);

						// in either case, write back is the same
						cpu_Write_Back_Addr = (uint32_t)(cpu_Temp_Addr - 4);

						if (cpu_Multi_Before) { cpu_Temp_Addr -= 4; }

						if (cpu_Special_Inc)
						{
							cpu_Write_Back_Addr -= 0x3C;
							cpu_Temp_Addr -= 0x3C;
							cpu_Special_Inc = false;
						}
					}
					else
					{
						if (cpu_Multi_Before) { cpu_Temp_Addr += 4; }
					}

					// swap out registers for user mode ones
					if (cpu_Multi_S_Bit && !Use_Reg_15)
					{
						cpu_Multi_Swap = true;
						cpu_Temp_Mode = cpu_Regs[16] & 0x1F;

						cpu_Swap_Regs(0x10, false, false);
					}
					break;

				case 5:
					// branch
					cpu_Instr_Type = cpu_Internal_And_Branch_1_ARM;

					ofst = (uint32_t)((cpu_Instr_ARM_2 & 0xFFFFFF) << 2);

					// offset is signed
					if ((ofst & 0x2000000) == 0x2000000) { ofst = (uint32_t)(ofst | 0xFC000000); }

					cpu_Temp_Reg = (uint32_t)(cpu_Regs[15] + ofst);

					// Link if link bit set
					if ((cpu_Instr_ARM_2 & 0x1000000) == 0x1000000)
					{
						cpu_Regs[14] = (uint32_t)(cpu_Regs[15] - 4);
					}
					break;

				case 6:
					// Coprocessor Instruction (treat as Undefined Opcode Exception)
					cpu_Instr_Type = cpu_Prefetch_And_SWI_Undef;
					cpu_Exception_Type = cpu_Undef_Exc;
					break;

				case 7:
					if ((cpu_Instr_ARM_2 & 0x1000000) == 0x1000000)
					{
						// software interrupt
						cpu_Instr_Type = cpu_Prefetch_And_SWI_Undef;
						cpu_Exception_Type = cpu_SWI_Exc;
					}
					else
					{
						// Coprocessor Instruction (treat as Undefined Opcode Exception unless it is mrc / mcr to cp14)
						if ((cpu_Instr_ARM_2 & 0x10) == 0x10)
						{
							// only cp14 responds
							if ((cpu_Instr_ARM_2 & 0xF00) == 0xE00)
							{
								cpu_Instr_Type = cpu_Prefetch_And_Load_Store_ARM;
								
								// MRC load, MCR store
								cpu_LS_Is_Load = ((cpu_Instr_ARM_2 & 0x100000) == 0x100000);
								cpu_Next_Load_Store_Type = cpu_Load_Store_CPR_ARM;

								cpu_Temp_Reg_Ptr = (cpu_Instr_ARM_2 >>12) & 0xF;
							}
							else
							{
								cpu_Instr_Type = cpu_Prefetch_And_SWI_Undef;
								cpu_Exception_Type = cpu_Undef_Exc;
							}
						}
						else
						{
							cpu_Instr_Type = cpu_Prefetch_And_SWI_Undef;
							cpu_Exception_Type = cpu_Undef_Exc;
						}
					}
					break;
			}
		}
	}

	void GBA_System::cpu_Mul_Swap_Decode_ARM()
	{
		int64_t s1 = 0;
		int64_t s2 = 0;
		int64_t sf1 = 0;
		int64_t sf2 = 0;
		
		switch ((cpu_Instr_ARM_2 >> 22) & 0x7)
		{
			case 0x0:
			case 0x1:
				// Multiply
				cpu_Instr_Type = cpu_Multiply_ARM;

				cpu_Calculate_Mul_Cycles();

				cpu_ALU_Long_Result = cpu_Regs[(cpu_Instr_ARM_2 >> 8) & 0xF];
				cpu_ALU_Long_Result *= cpu_Regs[cpu_Instr_ARM_2 & 0xF];

				if ((cpu_Instr_ARM_2 & 0x00200000) == 0x00200000)
				{
					cpu_ALU_Long_Result += cpu_Regs[(cpu_Instr_ARM_2 >> 12) & 0xF];
				}

				cpu_ALU_Long_Result &= cpu_Cast_Int;

				if ((cpu_Instr_ARM_2 & 0x00100000) == 0x00100000)
				{
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Neg_Compare) == cpu_Neg_Compare);
					cpu_FlagZset(cpu_ALU_Long_Result == 0);
				}

				// mul does not effect R15
				if (((cpu_Instr_ARM_2 >> 16) & 0xF) != 0xF)
				{
					cpu_Regs[(cpu_Instr_ARM_2 >> 16) & 0xF] = (uint32_t)cpu_ALU_Long_Result;
				}
				break;

			case 0x2:
				// Multiply Long - Unsigned
				cpu_Instr_Type = cpu_Multiply_ARM;

				cpu_Calculate_Mul_Cycles_UL();

				cpu_ALU_Long_Result = cpu_Regs[(cpu_Instr_ARM_2 >> 8) & 0xF];
				cpu_ALU_Long_Result *= cpu_Regs[cpu_Instr_ARM_2 & 0xF];

				if ((cpu_Instr_ARM_2 & 0x00200000) == 0x00200000)
				{

					uint64_t a1 = cpu_Regs[(cpu_Instr_ARM_2 >> 12) & 0xF];
					uint64_t a2 = cpu_Regs[(cpu_Instr_ARM_2 >> 16) & 0xF];
					a2 = a2 << 32;
					cpu_ALU_Long_Result += (a1 + a2);
				}

				if ((cpu_Instr_ARM_2 & 0x00100000) == 0x00100000)
				{
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Long_Neg_Compare) == cpu_Long_Neg_Compare);
					cpu_FlagZset(cpu_ALU_Long_Result == 0);

					// it appears the carry flag depends on the signs of the operands, but if the first operand is 0,1
					// then it does not change (probably multiplier takes a short cut for these cases)
					// and changes differently if it is -1
					sf1 = (int32_t)cpu_Regs[cpu_Instr_ARM_2 & 0xF];
					sf2 = (int32_t)cpu_Regs[(cpu_Instr_ARM_2 >> 8) & 0xF];
					if (sf2 == -1)
					{
						// maybe its a carry from lower 16 bits)???
						if ((sf1 & 0xFFFF) >= 2) { cpu_FlagCset(true); }
						else { cpu_FlagCset(false); }
					}
					else if ((sf2 != 0) && (sf2 != 1))
					{
						cpu_FlagCset(((sf1 & 0x80000000) == 0x80000000));
					}
				}

				// mul does not effect R15
				if (((cpu_Instr_ARM_2 >> 12) & 0xF) != 0xF)
				{
					cpu_Regs[(cpu_Instr_ARM_2 >> 12) & 0xF] = (uint32_t)cpu_ALU_Long_Result;
				}
				if (((cpu_Instr_ARM_2 >> 16) & 0xF) != 0xF)
				{
					cpu_Regs[(cpu_Instr_ARM_2 >> 16) & 0xF] = (uint32_t)(cpu_ALU_Long_Result >> 32);
				}
				break;

			case 0x3:
				// Multiply Long - Signed
				cpu_Instr_Type = cpu_Multiply_ARM;

				cpu_Calculate_Mul_Cycles_SL();

				s1 = (int32_t)cpu_Regs[cpu_Instr_ARM_2 & 0xF];
				s2 = (int32_t)cpu_Regs[(cpu_Instr_ARM_2 >> 8) & 0xF];

				cpu_ALU_Signed_Long_Result = s1 * s2;

				cpu_ALU_Long_Result = (uint64_t)cpu_ALU_Signed_Long_Result;

				if ((cpu_Instr_ARM_2 & 0x00200000) == 0x00200000)
				{
					uint64_t a1 = cpu_Regs[(cpu_Instr_ARM_2 >> 12) & 0xF];
					uint64_t a2 = cpu_Regs[(cpu_Instr_ARM_2 >> 16) & 0xF];
					a2 = a2 << 32;
					cpu_ALU_Long_Result += (a1 + a2);
				}

				if ((cpu_Instr_ARM_2 & 0x00100000) == 0x00100000)
				{
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Long_Neg_Compare) == cpu_Long_Neg_Compare);
					cpu_FlagZset(cpu_ALU_Long_Result == 0);

					// it appears the carry flag depends on the signs of the operands, but if the first operand is 0,1,-1
					// then it does not change (probably multiplier takes a short cut for these cases)
					if ((s2 != 0) && (s2 != 1) && (s2 != -1))
					{
						cpu_FlagCset(!((s1 & 0x80000000) == (s2 & 0x80000000)));
					}
				}

				// mul does not effect R15
				if (((cpu_Instr_ARM_2 >> 12) & 0xF) != 0xF)
				{
					cpu_Regs[(cpu_Instr_ARM_2 >> 12) & 0xF] = (uint32_t)cpu_ALU_Long_Result;
				}
				if (((cpu_Instr_ARM_2 >> 16) & 0xF) != 0xF)
				{
					cpu_Regs[(cpu_Instr_ARM_2 >> 16) & 0xF] = (uint32_t)(cpu_ALU_Long_Result >> 32);
				}
				break;

			case 0x4:
			case 0x5:
			case 0x6:
			case 0x7:
				// Swap
				cpu_Instr_Type = cpu_Prefetch_Swap_ARM;
				cpu_Next_Load_Store_Type = cpu_Swap_ARM;

				cpu_Base_Reg_2 = (uint32_t)((cpu_Instr_ARM_2 >> 12) & 0xF);
				cpu_Base_Reg = cpu_Regs[(uint32_t)((cpu_Instr_ARM_2 >> 16) & 0xF)];
				cpu_Temp_Reg_Ptr = (uint32_t)(cpu_Instr_ARM_2 & 0xF);

				cpu_Swap_Store = false;
				break;
		}
	}

	void GBA_System::cpu_Execute_Internal_Only_ARM()
	{
		// local variables not stated (evaluated each time)
		uint32_t byte_mask = 0;
		uint32_t total_mask = 0;

		// Do Tracer stuff here
		switch (cpu_Exec_ARM)
		{
			case cpu_ARM_AND:
				cpu_ALU_Long_Result = cpu_Temp_Reg & cpu_ALU_Temp_Val;

				if (cpu_ALU_S_Bit && !cpu_Dest_Is_R15)
				{
					cpu_FlagCset(cpu_ALU_Shift_Carry == 1);
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Neg_Compare) == cpu_Neg_Compare);
					cpu_FlagZset(cpu_ALU_Long_Result == 0);
				}

				cpu_Regs[cpu_ALU_Reg_Dest] = (uint32_t)cpu_ALU_Long_Result;
				break;

			case cpu_ARM_EOR:
				cpu_ALU_Long_Result = cpu_Temp_Reg ^ cpu_ALU_Temp_Val;

				if (cpu_ALU_S_Bit && !cpu_Dest_Is_R15)
				{
					cpu_FlagCset(cpu_ALU_Shift_Carry == 1);
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Neg_Compare) == cpu_Neg_Compare);
					cpu_FlagZset(cpu_ALU_Long_Result == 0);
				}

				cpu_Regs[cpu_ALU_Reg_Dest] = (uint32_t)cpu_ALU_Long_Result;
				break;

			case cpu_ARM_SUB:
				cpu_ALU_Long_Result = cpu_Temp_Reg;
				cpu_ALU_Long_Result -= cpu_ALU_Temp_Val;

				if (cpu_ALU_S_Bit && !cpu_Dest_Is_R15)
				{
					cpu_FlagCset((cpu_ALU_Long_Result & cpu_Carry_Compare) != cpu_Carry_Compare);
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Neg_Compare) == cpu_Neg_Compare);

					cpu_ALU_Long_Result &= cpu_Cast_Int;

					cpu_FlagZset(cpu_ALU_Long_Result == 0);
					cpu_FlagVset(cpu_Calc_V_Flag_Sub(cpu_Temp_Reg, cpu_ALU_Temp_Val, (uint32_t)cpu_ALU_Long_Result));
				}

				cpu_Regs[cpu_ALU_Reg_Dest] = (uint32_t)cpu_ALU_Long_Result;
				break;

			case cpu_ARM_RSB:
				cpu_ALU_Long_Result = cpu_ALU_Temp_Val;
				cpu_ALU_Long_Result -= cpu_Temp_Reg;

				if (cpu_ALU_S_Bit && !cpu_Dest_Is_R15)
				{
					cpu_FlagCset((cpu_ALU_Long_Result & cpu_Carry_Compare) != cpu_Carry_Compare);
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Neg_Compare) == cpu_Neg_Compare);

					cpu_ALU_Long_Result &= cpu_Cast_Int;

					cpu_FlagZset(cpu_ALU_Long_Result == 0);
					cpu_FlagVset(cpu_Calc_V_Flag_Sub(cpu_ALU_Temp_Val, cpu_Temp_Reg, (uint32_t)cpu_ALU_Long_Result));
				}

				cpu_Regs[cpu_ALU_Reg_Dest] = (uint32_t)cpu_ALU_Long_Result;
				break;

			case cpu_ARM_ADD:
				cpu_ALU_Long_Result = cpu_Temp_Reg;
				cpu_ALU_Long_Result += cpu_ALU_Temp_Val;

				if (cpu_ALU_S_Bit && !cpu_Dest_Is_R15)
				{
					cpu_FlagCset((cpu_ALU_Long_Result & cpu_Carry_Compare) == cpu_Carry_Compare);
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Neg_Compare) == cpu_Neg_Compare);

					cpu_ALU_Long_Result &= cpu_Cast_Int;

					cpu_FlagZset(cpu_ALU_Long_Result == 0);
					cpu_FlagVset(cpu_Calc_V_Flag_Add(cpu_Temp_Reg, cpu_ALU_Temp_Val, (uint32_t)cpu_ALU_Long_Result));
				}

				cpu_Regs[cpu_ALU_Reg_Dest] = (uint32_t)cpu_ALU_Long_Result;
				break;

			case cpu_ARM_ADC:
				cpu_ALU_Long_Result = cpu_Temp_Reg;
				cpu_ALU_Long_Result += cpu_ALU_Temp_Val;
				cpu_ALU_Long_Result += (uint64_t)(cpu_FlagCget() ? 1 : 0);

				if (cpu_ALU_S_Bit && !cpu_Dest_Is_R15)
				{
					cpu_FlagCset((cpu_ALU_Long_Result & cpu_Carry_Compare) == cpu_Carry_Compare);
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Neg_Compare) == cpu_Neg_Compare);

					cpu_ALU_Long_Result &= cpu_Cast_Int;

					cpu_FlagZset(cpu_ALU_Long_Result == 0);
					cpu_FlagVset(cpu_Calc_V_Flag_Add(cpu_Temp_Reg, cpu_ALU_Temp_Val, (uint32_t)cpu_ALU_Long_Result));
				}

				cpu_Regs[cpu_ALU_Reg_Dest] = (uint32_t)cpu_ALU_Long_Result;
				break;

			case cpu_ARM_SBC:
				cpu_ALU_Long_Result = cpu_Temp_Reg;
				cpu_ALU_Long_Result -= cpu_ALU_Temp_Val;
				cpu_ALU_Long_Result -= (uint64_t)(cpu_FlagCget() ? 0 : 1);

				if (cpu_ALU_S_Bit && !cpu_Dest_Is_R15)
				{
					cpu_FlagCset((cpu_ALU_Long_Result & cpu_Carry_Compare) != cpu_Carry_Compare);
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Neg_Compare) == cpu_Neg_Compare);

					cpu_ALU_Long_Result &= cpu_Cast_Int;

					cpu_FlagZset(cpu_ALU_Long_Result == 0);
					cpu_FlagVset(cpu_Calc_V_Flag_Sub(cpu_Temp_Reg, cpu_ALU_Temp_Val, (uint32_t)cpu_ALU_Long_Result));
				}

				cpu_Regs[cpu_ALU_Reg_Dest] = (uint32_t)cpu_ALU_Long_Result;
				break;

			case cpu_ARM_RSC:
				cpu_ALU_Long_Result = cpu_ALU_Temp_Val;
				cpu_ALU_Long_Result -= cpu_Temp_Reg;
				cpu_ALU_Long_Result -= (uint64_t)(cpu_FlagCget() ? 0 : 1);

				if (cpu_ALU_S_Bit && !cpu_Dest_Is_R15)
				{
					cpu_FlagCset((cpu_ALU_Long_Result & cpu_Carry_Compare) != cpu_Carry_Compare);
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Neg_Compare) == cpu_Neg_Compare);

					cpu_ALU_Long_Result &= cpu_Cast_Int;

					cpu_FlagZset(cpu_ALU_Long_Result == 0);
					cpu_FlagVset(cpu_Calc_V_Flag_Sub(cpu_ALU_Temp_Val, cpu_Temp_Reg, (uint32_t)cpu_ALU_Long_Result));
				}

				cpu_Regs[cpu_ALU_Reg_Dest] = (uint32_t)cpu_ALU_Long_Result;
				break;

			case cpu_ARM_TST:
				cpu_ALU_Long_Result = cpu_Temp_Reg & cpu_ALU_Temp_Val;

				if (cpu_ALU_S_Bit)
				{
					cpu_FlagCset(cpu_ALU_Shift_Carry == 1);
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Neg_Compare) == cpu_Neg_Compare);
					cpu_FlagZset(cpu_ALU_Long_Result == 0);
				}
				break;

			case cpu_ARM_TEQ:
				cpu_ALU_Long_Result = cpu_Temp_Reg ^ cpu_ALU_Temp_Val;

				if (cpu_ALU_S_Bit)
				{
					cpu_FlagCset(cpu_ALU_Shift_Carry == 1);
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Neg_Compare) == cpu_Neg_Compare);
					cpu_FlagZset(cpu_ALU_Long_Result == 0);
				}
				break;

			case cpu_ARM_CMP:
				cpu_ALU_Long_Result = cpu_Temp_Reg;
				cpu_ALU_Long_Result -= cpu_ALU_Temp_Val;

				if (cpu_ALU_S_Bit)
				{
					cpu_FlagCset((cpu_ALU_Long_Result & cpu_Carry_Compare) != cpu_Carry_Compare);
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Neg_Compare) == cpu_Neg_Compare);

					cpu_ALU_Long_Result &= cpu_Cast_Int;

					cpu_FlagZset(cpu_ALU_Long_Result == 0);
					cpu_FlagVset(cpu_Calc_V_Flag_Sub(cpu_Temp_Reg, cpu_ALU_Temp_Val, (uint32_t)cpu_ALU_Long_Result));
				}
				break;

			case cpu_ARM_CMN:
				cpu_ALU_Long_Result = cpu_Temp_Reg;
				cpu_ALU_Long_Result += cpu_ALU_Temp_Val;

				if (cpu_ALU_S_Bit)
				{
					cpu_FlagCset((cpu_ALU_Long_Result & cpu_Carry_Compare) == cpu_Carry_Compare);
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Neg_Compare) == cpu_Neg_Compare);

					cpu_ALU_Long_Result &= cpu_Cast_Int;

					cpu_FlagZset(cpu_ALU_Long_Result == 0);
					cpu_FlagVset(cpu_Calc_V_Flag_Add(cpu_Temp_Reg, cpu_ALU_Temp_Val, (uint32_t)cpu_ALU_Long_Result));
				}
				break;

			case cpu_ARM_ORR:
				cpu_ALU_Long_Result = cpu_Temp_Reg | cpu_ALU_Temp_Val;

				if (cpu_ALU_S_Bit && !cpu_Dest_Is_R15)
				{
					cpu_FlagCset(cpu_ALU_Shift_Carry == 1);
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Neg_Compare) == cpu_Neg_Compare);
					cpu_FlagZset(cpu_ALU_Long_Result == 0);
				}

				cpu_Regs[cpu_ALU_Reg_Dest] = (uint32_t)cpu_ALU_Long_Result;
				break;

			case cpu_ARM_MOV:
				cpu_ALU_Long_Result = cpu_ALU_Temp_Val;

				if (cpu_ALU_S_Bit && !cpu_Dest_Is_R15)
				{
					cpu_FlagCset(cpu_ALU_Shift_Carry == 1);
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Neg_Compare) == cpu_Neg_Compare);
					cpu_FlagZset(cpu_ALU_Long_Result == 0);
				}

				cpu_Regs[cpu_ALU_Reg_Dest] = (uint32_t)cpu_ALU_Long_Result;
				break;

			case cpu_ARM_BIC:
				cpu_ALU_Long_Result = cpu_Temp_Reg & (~cpu_ALU_Temp_Val);

				cpu_ALU_Long_Result &= cpu_Cast_Int;

				if (cpu_ALU_S_Bit && !cpu_Dest_Is_R15)
				{
					cpu_FlagCset(cpu_ALU_Shift_Carry == 1);
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Neg_Compare) == cpu_Neg_Compare);
					cpu_FlagZset(cpu_ALU_Long_Result == 0);
				}

				cpu_Regs[cpu_ALU_Reg_Dest] = (uint32_t)cpu_ALU_Long_Result;
				break;

			case cpu_ARM_MVN:
				cpu_ALU_Long_Result = ~((uint64_t)cpu_ALU_Temp_Val);

				cpu_ALU_Long_Result &= cpu_Cast_Int;

				if (cpu_ALU_S_Bit && !cpu_Dest_Is_R15)
				{
					cpu_FlagCset(cpu_ALU_Shift_Carry == 1);
					cpu_FlagNset((cpu_ALU_Long_Result & cpu_Neg_Compare) == cpu_Neg_Compare);
					cpu_FlagZset(cpu_ALU_Long_Result == 0);
				}

				cpu_Regs[cpu_ALU_Reg_Dest] = (uint32_t)cpu_ALU_Long_Result;
				break;

			case cpu_ARM_MSR:
				cpu_FlagI_Old = cpu_FlagIget();
				
				if ((cpu_Instr_ARM_2 & 0x10000) == 0x10000) { byte_mask |= 0x000000FF; }
				if ((cpu_Instr_ARM_2 & 0x20000) == 0x20000) { byte_mask |= 0x0000FF00; }
				if ((cpu_Instr_ARM_2 & 0x40000) == 0x40000) { byte_mask |= 0x00FF0000; }
				if ((cpu_Instr_ARM_2 & 0x80000) == 0x80000) { byte_mask |= 0xFF000000; }

				if ((cpu_Instr_ARM_2 & 0x400000) == 0x0)
				{
					// user (unpriviliged)
					if ((cpu_Regs[16] & 0x1F) == 0x10)
					{
						total_mask = byte_mask & cpu_User_Mask;
					}
					else
					{
						if ((cpu_ALU_Temp_Val & cpu_State_Mask) != 0)
						{
							// architecturally unpredictable, but on hardwarae has no ill effects (ex. feline.gba transparency when seen by lab rat.)
							total_mask = byte_mask & (cpu_User_Mask | cpu_Priv_Mask);
						}
						else
						{
							total_mask = byte_mask & (cpu_User_Mask | cpu_Priv_Mask);
						}
					}

					//upper bit of mode must always be set
					cpu_ALU_Temp_Val |= 0x10;

					cpu_Swap_Regs(((cpu_Regs[16] & ~total_mask) | (cpu_ALU_Temp_Val & total_mask)) & 0x1F, false, false);
					cpu_Regs[16] = (cpu_Regs[16] & ~total_mask) | (cpu_ALU_Temp_Val & total_mask);
				}
				else
				{
					//upper bit of mode must always be set for spsr as well
					cpu_ALU_Temp_Val |= 0x10;
						
					// user and system have no SPSR to write to
					if (((cpu_Regs[16] & 0x1F) == 0x10) || ((cpu_Regs[16] & 0x1F) == 0x1F))
					{
						// unpredictable
					}
					else
					{
						total_mask = byte_mask & (cpu_User_Mask | cpu_Priv_Mask | cpu_State_Mask);
						cpu_Regs[17] = (cpu_Regs[17] & ~total_mask) | (cpu_ALU_Temp_Val & total_mask);
					}
				}
				break;

			case cpu_ARM_MSR_Glitchy:
				// without bit 21 set, behaves like a mov reg to reg with no other effects
				// It can also be a branch
				if (cpu_ALU_Reg_Dest == 0xF)
				{
					cpu_Instr_Type = cpu_Internal_And_Branch_1_ARM;
					cpu_Temp_Reg = cpu_Regs[cpu_ALU_Reg_Src];
				}
				else
				{
					cpu_Regs[cpu_ALU_Reg_Dest] = cpu_Regs[cpu_ALU_Reg_Src];
				}
				break;

			case cpu_ARM_MRS:
				if ((cpu_Instr_ARM_2 & 0x400000) == 0x0)
				{
					cpu_Regs[(cpu_Instr_ARM_2 >> 12) & 0xF] = cpu_Regs[16];
				}
				else
				{
					// user and system have no SPSR to read from
					if (((cpu_Regs[16] & 0x1F) == 0x10) || ((cpu_Regs[16] & 0x1F) == 0x1F))
					{
						cpu_Regs[(cpu_Instr_ARM_2 >> 12) & 0xF] = cpu_Regs[16];
					}
					else
					{
						cpu_Regs[(cpu_Instr_ARM_2 >> 12) & 0xF] = cpu_Regs[17];
					}
				}
				break;
		}
	}

	void GBA_System::cpu_ARM_Spec_Bx()
	{
		switch (cpu_Instr_Type)
		{
			case cpu_Internal_And_Prefetch_ARM_Spec_Bx:
				// In this code path the instruction takes only one internal cycle, a pretech is also done
				// opcodes whose condition check fails also go here, as well as second cycle of pipeline refill
				if (cpu_Fetch_Cnt == 0)
				{
					cpu_Fetch_Wait = Wait_State_Access_16_Instr(cpu_Regs[15], cpu_Seq_Access);

					cpu_IRQ_Input_Use = cpu_IRQ_Input;
				}

				cpu_Fetch_Cnt += 1;

				if (cpu_Fetch_Cnt == cpu_Fetch_Wait)
				{
					cpu_Instr_TMB_0 = Read_Memory_16(cpu_Regs[15]);
					cpu_Regs[15] += 2;

					cpu_Instr_TMB_2 = cpu_Instr_TMB_1;
					cpu_Instr_TMB_1 = cpu_Instr_TMB_0;

					if (cpu_IRQ_Input_Use && !cpu_FlagIget()) { cpu_Instr_Type = cpu_Prefetch_IRQ; }
					else { cpu_Decode_TMB(); }

					cpu_Fetch_Cnt = 0;
					cpu_Fetch_Wait = 0;

					cpu_Seq_Access = true;
				}
				break;

			case cpu_Internal_And_Prefetch_2_ARM_Spec_Bx:
				// In this code path the instruction takes 2 internal cycles, a pretech is also done
				// so necessarily the condition code check happens here, and interrupts may occur if it fails
				// TODO: In ARM mode, does a failed condition execute 1 cycle or 2? (For now assume 1)
				if (cpu_Fetch_Cnt == 0)
				{
					cpu_Fetch_Wait = Wait_State_Access_16_Instr(cpu_Regs[15], cpu_Seq_Access);

					cpu_IRQ_Input_Use = cpu_IRQ_Input;
				}

				cpu_Fetch_Cnt += 1;

				if (cpu_Fetch_Cnt == cpu_Fetch_Wait)
				{
					cpu_Instr_TMB_0 = Read_Memory_16(cpu_Regs[15]);
					cpu_Regs[15] += 2;

					cpu_Instr_Type = cpu_Internal_Can_Save_TMB;

					// instructions with internal cycles revert to non-sequential accesses 
					cpu_Seq_Access = false;

					cpu_Fetch_Cnt = 0;
					cpu_Fetch_Wait = 0;
				}
				break;

			case cpu_Internal_And_Prefetch_3_ARM_Spec_Bx:
				// This code path comes from instructions that modify CPSR (only from ARM mode)
				// if we end up in thumb state, invalidate instruction pipeline
				// otherwise check interrupts
				// NOTE: Here we must use the old value of the I flag (taken care of during decode)
				if (cpu_Fetch_Cnt == 0)
				{
					cpu_Fetch_Wait = Wait_State_Access_16_Instr(cpu_Regs[15], cpu_Seq_Access);

					cpu_IRQ_Input_Use = cpu_IRQ_Input;
				}

				cpu_Fetch_Cnt += 1;

				if (cpu_Fetch_Cnt == cpu_Fetch_Wait)
				{
					cpu_Instr_TMB_0 = Read_Memory_16(cpu_Regs[15]);
					cpu_Regs[15] += 2;

					if (!cpu_Thumb_Mode)
					{
						// invalidate the instruction pipeline
						cpu_Instr_Type = cpu_Prefetch_Only_1_ARM;

						cpu_Seq_Access = false;
					}
					else
					{
						cpu_Instr_TMB_2 = cpu_Instr_TMB_1;
						cpu_Instr_TMB_1 = cpu_Instr_TMB_0;

						if (cpu_IRQ_Input_Use && !cpu_FlagI_Old) { cpu_Instr_Type = cpu_Prefetch_IRQ; }
						else { cpu_Decode_TMB(); }

						cpu_Seq_Access = true;
					}

					cpu_Fetch_Cnt = 0;
					cpu_Fetch_Wait = 0;
				}
				break;

			case cpu_Internal_And_Branch_1_ARM_Spec_Bx:
				// decide whether or not to branch. If no branch taken, interrupts may occur
				if (cpu_Fetch_Cnt == 0)
				{
					cpu_Fetch_Wait = Wait_State_Access_16_Instr(cpu_Regs[15], cpu_Seq_Access);

					cpu_IRQ_Input_Use = cpu_IRQ_Input;
				}

				cpu_Fetch_Cnt += 1;

				if (cpu_Fetch_Cnt == cpu_Fetch_Wait)
				{
					cpu_Instr_TMB_0 = Read_Memory_16(cpu_Regs[15]);

					cpu_Regs[15] = cpu_Temp_Reg;

					// Invalidate instruction pipeline
					cpu_Instr_Type = cpu_Prefetch_Pipeline_Refill_TMB;

					cpu_Fetch_Cnt = 0;
					cpu_Fetch_Wait = 0;

					cpu_Seq_Access = false;
				}
				break;

			case cpu_Internal_And_Branch_2_ARM_Spec_Bx:
				// this code path comes from an ALU instruction in ARM mode using R15 as the destination register
				if (cpu_Fetch_Cnt == 0)
				{
					cpu_FlagI_Old = cpu_FlagIget();

					cpu_Fetch_Wait = Wait_State_Access_16_Instr(cpu_Regs[15], cpu_Seq_Access);

					cpu_IRQ_Input_Use = cpu_IRQ_Input;
				}

				cpu_Fetch_Cnt += 1;

				if (cpu_Fetch_Cnt == cpu_Fetch_Wait)
				{
					cpu_Instr_TMB_0 = Read_Memory_16(cpu_Regs[15]);

					cpu_Regs[15] = cpu_Regs[18];

					// if S bit set in the instruction (can only happen in ARM mode) copy SPSR to CPSR
					if (cpu_ALU_S_Bit)
					{
						if (((cpu_Regs[16] & 0x1F) == 0x10) || ((cpu_Regs[16] & 0x1F) == 0x1F))
						{
							// nothing to swap
						}
						else
						{
							//upper bit of mode must always be set
							cpu_Swap_Regs((cpu_Regs[17] & 0x1F) | 0x10, false, true);
						}

						if (cpu_FlagTget()) { cpu_Thumb_Mode = true; }
						else { cpu_Thumb_Mode = false; cpu_Clear_Pipeline = true; }

						cpu_ALU_S_Bit = false;
					}

					// Invalidate instruction pipeline if necessary
					if (cpu_Clear_Pipeline)
					{
						if (cpu_Thumb_Mode) { cpu_Instr_Type = cpu_Prefetch_Pipeline_Refill_TMB; }
						else { cpu_Instr_Type = cpu_Prefetch_Only_1_ARM; }
						cpu_Seq_Access = false;
					}
					else
					{
						cpu_Regs[15] += 2;

						cpu_Instr_TMB_2 = cpu_Instr_TMB_1;
						cpu_Instr_TMB_1 = cpu_Instr_TMB_0;

						if (cpu_IRQ_Input_Use && !cpu_FlagI_Old) { cpu_Instr_Type = cpu_Prefetch_IRQ; }
						else { cpu_Decode_TMB(); }

						cpu_Seq_Access = true;
					}

					cpu_Fetch_Cnt = 0;
					cpu_Fetch_Wait = 0;
				}
				break;

			case cpu_Internal_And_Branch_3_ARM_Spec_Bx:
				// This code path comes from an ALU instruction in ARM mode using R15 as the destination register
				// and the shift is defined by another register (therefore taking an extra cycle to complete)
				if (cpu_Fetch_Cnt == 0)
				{
					cpu_Fetch_Wait = Wait_State_Access_16_Instr(cpu_Regs[15], cpu_Seq_Access);

					cpu_IRQ_Input_Use = cpu_IRQ_Input;
				}

				cpu_Fetch_Cnt += 1;

				if (cpu_Fetch_Cnt == cpu_Fetch_Wait)
				{
					cpu_Instr_TMB_0 = Read_Memory_16(cpu_Regs[15]);

					cpu_Instr_Type = cpu_Internal_And_Branch_4_ARM_Spec_Bx;

					cpu_Fetch_Cnt = 0;
					cpu_Fetch_Wait = 0;
				}
				break;

			case cpu_Prefetch_Only_1_ARM_Spec_Bx:
				// In this code path the instruction pipeline is being refilled, and is part of an atomic instruction (cannot be interrupted)
				// so no instruction execution takes place
				if (cpu_Fetch_Cnt == 0)
				{
					cpu_Fetch_Wait = Wait_State_Access_16_Instr(cpu_Regs[15], cpu_Seq_Access);
				}

				cpu_Fetch_Cnt += 1;

				if (cpu_Fetch_Cnt == cpu_Fetch_Wait)
				{
					cpu_Instr_TMB_0 = Read_Memory_16(cpu_Regs[15]);
					cpu_Regs[15] += 2;

					cpu_Instr_TMB_2 = cpu_Instr_TMB_1;
					cpu_Instr_TMB_1 = cpu_Instr_TMB_0;

					cpu_Fetch_Cnt = 0;
					cpu_Fetch_Wait = 0;

					cpu_Instr_Type = cpu_Internal_And_Prefetch_TMB;
					cpu_Seq_Access = true;
				}
				break;

			case cpu_Prefetch_And_Load_Store_ARM_Spec_Bx:
				// First cycle of load / store, cannot be interrupted (if executed), prefetch occurs
				if (cpu_Fetch_Cnt == 0)
				{
					cpu_Fetch_Wait = Wait_State_Access_16_Instr(cpu_Regs[15], cpu_Seq_Access);

					cpu_IRQ_Input_Use = cpu_IRQ_Input;
				}

				cpu_Fetch_Cnt += 1;

				if (cpu_Fetch_Cnt == cpu_Fetch_Wait)
				{
					cpu_Instr_TMB_0 = Read_Memory_16(cpu_Regs[15]);
					cpu_Regs[15] += 2;

					// adjust for special Bx encodings
					cpu_Instr_Type = cpu_Next_Load_Store_Type + 20;
					cpu_Seq_Access = false;

					cpu_Fetch_Cnt = 0;
					cpu_Fetch_Wait = 0;
				}
				break;

			case cpu_Load_Store_Word_ARM_Spec_Bx:
				// Single load / store word, last cycle of a write can be interrupted
				// Can be interrupted by an abort, but those don't occur in GBA
				if (cpu_Fetch_Cnt == 0)
				{
					// 32 bit fetch regardless of mode
					cpu_Fetch_Wait = Wait_State_Access_32(cpu_Temp_Addr, cpu_Seq_Access);

					cpu_IRQ_Input_Use = cpu_IRQ_Input;
				}

				cpu_Fetch_Cnt += 1;

				if (cpu_Fetch_Cnt == cpu_Fetch_Wait)
				{
					if (cpu_LS_Is_Load)
					{
						// deal with misaligned accesses
						if ((cpu_Temp_Addr & 3) == 0)
						{
							cpu_Regs[cpu_Temp_Reg_Ptr] = Read_Memory_32(cpu_Temp_Addr);
						}
						else
						{
							cpu_ALU_Temp_Val = Read_Memory_32(cpu_Temp_Addr);

							for (int i = 0; i < (cpu_Temp_Addr & 3); i++)
							{
								cpu_ALU_Temp_Val = (uint32_t)((cpu_ALU_Temp_Val >> 8) | ((cpu_ALU_Temp_Val & 0xFF) << 24));
							}

							cpu_Regs[cpu_Temp_Reg_Ptr] = cpu_ALU_Temp_Val;
						}

						if (cpu_Overwrite_Base_Reg) { cpu_Regs[cpu_Base_Reg] = cpu_Write_Back_Addr; }

						if (cpu_Temp_Reg_Ptr == 15)
						{
							// Invalidate instruction pipeline
							cpu_Invalidate_Pipeline = true;
							cpu_Instr_Type = cpu_Internal_Can_Save_TMB;
						}
						else if (cpu_Overwrite_Base_Reg && (cpu_Base_Reg == 15))
						{
							// Invalidate instruction pipeline
							// address uses pre-incremented value
							cpu_Regs[15] += 2;
							cpu_Invalidate_Pipeline = true;
							cpu_Instr_Type = cpu_Internal_Can_Save_TMB;
						}
						else
						{
							// if the next cycle is a memory access, one cycle can be saved
							cpu_Instr_Type = cpu_Internal_Can_Save_TMB;
						}
					}
					else
					{
						Write_Memory_32(cpu_Temp_Addr, cpu_Regs[cpu_Temp_Reg_Ptr]);

						if (cpu_Overwrite_Base_Reg) { cpu_Regs[cpu_Base_Reg] = cpu_Write_Back_Addr; }

						if (cpu_Overwrite_Base_Reg && (cpu_Base_Reg == 15))
						{
							cpu_Instr_Type = cpu_Prefetch_Pipeline_Refill_TMB;
						}
						else
						{
							// when writing, there is no last internal cycle, proceed to the next instruction
							// also check for interrupts
							cpu_Instr_TMB_2 = cpu_Instr_TMB_1;
							cpu_Instr_TMB_1 = cpu_Instr_TMB_0;

							if (cpu_IRQ_Input_Use && !cpu_FlagIget()) { cpu_Instr_Type = cpu_Prefetch_IRQ; }
							else { cpu_Decode_TMB(); }
						}
					}

					cpu_Seq_Access = false; // sequential access always false after memory access
					cpu_Fetch_Cnt = 0;
					cpu_Fetch_Wait = 0;
				}
				break;

			case cpu_Load_Store_Half_ARM_Spec_Bx:
				// Single load / store half word, last cycle of a write can be interrupted
				// Can be interrupted by an abort, but those don't occur in GBA
				if (cpu_Fetch_Cnt == 0)
				{
					// 16 bit fetch regardless of mode
					cpu_Fetch_Wait = Wait_State_Access_16(cpu_Temp_Addr, cpu_Seq_Access);

					cpu_IRQ_Input_Use = cpu_IRQ_Input;
				}

				cpu_Fetch_Cnt += 1;

				if (cpu_Fetch_Cnt == cpu_Fetch_Wait)
				{
					if (cpu_LS_Is_Load)
					{
						// deal with misaligned accesses
						if ((cpu_Temp_Addr & 1) == 0)
						{
							cpu_ALU_Temp_Val = Read_Memory_16(cpu_Temp_Addr);

							if (cpu_Sign_Extend_Load)
							{
								if ((cpu_ALU_Temp_Val & 0x8000) == 0x8000)
								{
									cpu_ALU_Temp_Val = (uint32_t)(cpu_ALU_Temp_Val | 0xFFFF0000);
								}
							}

							cpu_Regs[cpu_Temp_Reg_Ptr] = cpu_ALU_Temp_Val;
						}
						else
						{
							if (cpu_Sign_Extend_Load)
							{
								cpu_ALU_Temp_Val = Read_Memory_16(cpu_Temp_Addr);

								cpu_ALU_Temp_Val >>= 8;

								if ((cpu_ALU_Temp_Val & 0x80) == 0x80)
								{
									cpu_ALU_Temp_Val = (uint32_t)(cpu_ALU_Temp_Val | 0xFFFFFF00);
								}

								cpu_Regs[cpu_Temp_Reg_Ptr] = cpu_ALU_Temp_Val;
							}
							else
							{
								cpu_ALU_Temp_Val = Read_Memory_16(cpu_Temp_Addr);

								cpu_ALU_Temp_Val = (uint32_t)((cpu_ALU_Temp_Val >> 8) | ((cpu_ALU_Temp_Val & 0xFF) << 24));

								cpu_Regs[cpu_Temp_Reg_Ptr] = cpu_ALU_Temp_Val;
							}
						}

						if (cpu_Overwrite_Base_Reg) { cpu_Regs[cpu_Base_Reg] = cpu_Write_Back_Addr; }

						if (cpu_Temp_Reg_Ptr == 15)
						{
							// Invalidate instruction pipeline
							cpu_Invalidate_Pipeline = true;
							cpu_Instr_Type = cpu_Internal_Can_Save_TMB;
						}
						else if (cpu_Overwrite_Base_Reg && (cpu_Base_Reg == 15))
						{
							// Invalidate instruction pipeline
							// address uses incremented value
							cpu_Regs[15] += 2;
							cpu_Invalidate_Pipeline = true;
							cpu_Instr_Type = cpu_Internal_Can_Save_TMB;
						}
						else
						{
							// if the next cycle is a memory access, one cycle can be saved
							cpu_Instr_Type = cpu_Internal_Can_Save_TMB;
						}
					}
					else
					{
						Write_Memory_16(cpu_Temp_Addr, (uint16_t)(cpu_Regs[cpu_Temp_Reg_Ptr] & 0xFFFF));

						if (cpu_Overwrite_Base_Reg) { cpu_Regs[cpu_Base_Reg] = cpu_Write_Back_Addr; }

						if (cpu_Overwrite_Base_Reg && (cpu_Base_Reg == 15))
						{
							cpu_Regs[15] += 2;
							cpu_Instr_Type = cpu_Prefetch_Pipeline_Refill_TMB;
						}
						else
						{
							// when writing, there is no last internal cycle, proceed to the next instruction
							// also check for interrupts
							cpu_Instr_TMB_2 = cpu_Instr_TMB_1;
							cpu_Instr_TMB_1 = cpu_Instr_TMB_0;

							if (cpu_IRQ_Input_Use && !cpu_FlagIget()) { cpu_Instr_Type = cpu_Prefetch_IRQ; }
							else { cpu_Decode_TMB(); }
						}
					}

					cpu_Seq_Access = false; // sequential access always false after memory access
					cpu_Fetch_Cnt = 0;
					cpu_Fetch_Wait = 0;
				}
				break;

			case cpu_Load_Store_Byte_ARM_Spec_Bx:
				// Single load / store byte, last cycle of a write can be interrupted
				// Can be interrupted by an abort, but those don't occur in GBA
				if (cpu_Fetch_Cnt == 0)
				{
					// 8 bit fetch regardless of mode
					cpu_Fetch_Wait = Wait_State_Access_8(cpu_Temp_Addr, cpu_Seq_Access);

					cpu_IRQ_Input_Use = cpu_IRQ_Input;
				}

				cpu_Fetch_Cnt += 1;

				if (cpu_Fetch_Cnt == cpu_Fetch_Wait)
				{
					if (cpu_LS_Is_Load)
					{
						cpu_ALU_Temp_Val = Read_Memory_8(cpu_Temp_Addr);

						if (cpu_Sign_Extend_Load)
						{
							if ((cpu_ALU_Temp_Val & 0x80) == 0x80)
							{
								cpu_ALU_Temp_Val = (uint32_t)(cpu_ALU_Temp_Val | 0xFFFFFF00);
							}
						}

						cpu_Regs[cpu_Temp_Reg_Ptr] = cpu_ALU_Temp_Val;

						if (cpu_Overwrite_Base_Reg) { cpu_Regs[cpu_Base_Reg] = cpu_Write_Back_Addr; }

						if (cpu_Temp_Reg_Ptr == 15)
						{
							// Invalidate instruction pipeline
							cpu_Invalidate_Pipeline = true;
							cpu_Instr_Type = cpu_Internal_Can_Save_TMB;
						}
						else if (cpu_Overwrite_Base_Reg && (cpu_Base_Reg == 15))
						{
							// Invalidate instruction pipeline
							// address uses incremented value
							cpu_Regs[15] += 2;
							cpu_Invalidate_Pipeline = true;
							cpu_Instr_Type = cpu_Internal_Can_Save_TMB;
						}
						else
						{
							// if the next cycle is a memory access, one cycle can be saved
							cpu_Instr_Type = cpu_Internal_Can_Save_TMB;
						}
					}
					else
					{
						Write_Memory_8(cpu_Temp_Addr, (uint8_t)(cpu_Regs[cpu_Temp_Reg_Ptr] & 0xFF));

						if (cpu_Overwrite_Base_Reg) { cpu_Regs[cpu_Base_Reg] = cpu_Write_Back_Addr; }

						if (cpu_Overwrite_Base_Reg && (cpu_Base_Reg == 15))
						{
							cpu_Regs[15] += 2;
							cpu_Instr_Type = cpu_Prefetch_Pipeline_Refill_TMB;
						}
						else
						{
							// when writing, there is no last internal cycle, proceed to the next instruction
							// also check for interrupts
							cpu_Instr_TMB_2 = cpu_Instr_TMB_1;
							cpu_Instr_TMB_1 = cpu_Instr_TMB_0;

							if (cpu_IRQ_Input_Use && !cpu_FlagIget()) { cpu_Instr_Type = cpu_Prefetch_IRQ; }
							else { cpu_Decode_TMB(); }
						}
					}

					cpu_Seq_Access = false; // sequential access always false after memory access
					cpu_Fetch_Cnt = 0;
					cpu_Fetch_Wait = 0;
				}
				break;

			case cpu_Multi_Load_Store_ARM_Spec_Bx:
				// Repeated load / store operations, last cycle of a write can be interrupted
				// Can be interrupted by an abort, but those don't occur in GBA
				if (cpu_Fetch_Cnt == 0)
				{
					// update this here so the wait state processor knows about it for 32 bit accesses to VRAM and PALRAM
					cpu_Temp_Reg_Ptr = cpu_Regs_To_Access[cpu_Multi_List_Ptr];

					// 32 bit fetch regardless of mode
					cpu_Fetch_Wait = Wait_State_Access_32(cpu_Temp_Addr, cpu_Seq_Access);

					cpu_IRQ_Input_Use = cpu_IRQ_Input;
				}

				cpu_Fetch_Cnt += 1;

				if (cpu_Fetch_Cnt == cpu_Fetch_Wait)
				{
					if (cpu_LS_Is_Load)
					{
						cpu_Regs[cpu_Temp_Reg_Ptr] = Read_Memory_32(cpu_Temp_Addr);
					}
					else
					{
						Write_Memory_32(cpu_Temp_Addr, cpu_Regs[cpu_Temp_Reg_Ptr]);
					}

					// base register is updated after the first memory access
					if (cpu_LS_First_Access && cpu_Overwrite_Base_Reg)
					{
						if (cpu_Multi_Inc)
						{
							if (cpu_Multi_Before)
							{
								cpu_Regs[cpu_Base_Reg] = (uint32_t)(cpu_Temp_Addr + (4 * cpu_Multi_List_Size) - 4);
							}
							else
							{
								cpu_Regs[cpu_Base_Reg] = (uint32_t)(cpu_Temp_Addr + (4 * cpu_Multi_List_Size));
							}

							if (cpu_Special_Inc)
							{
								cpu_Regs[cpu_Base_Reg] += 0x3C;
							}
						}
						else
						{
							cpu_Regs[cpu_Base_Reg] = cpu_Write_Back_Addr;
						}

						cpu_LS_First_Access = false;
					}

					// always incrementing since addresses always start at the lowest one
					// always after because 'before' cases built into address at initialization
					cpu_Temp_Addr += 2;

					cpu_Multi_List_Ptr++;

					// if done, the next cycle depends on whether or not Reg 15 was written to
					if (cpu_Multi_List_Ptr == cpu_Multi_List_Size)
					{
						cpu_LDM_Glitch_Mode = false;

						// note that reg 15 cannot be used if swapping out regs, so glitch mode can only be enterred in ARM mode
						if (cpu_Multi_Swap)
						{
							// TODO: are there any cases of LDM glitch in Thumb mode in this case?
							cpu_LDM_Glitch_Mode = false;

							cpu_Swap_Regs(cpu_Temp_Mode, false, false);
						}

						if (cpu_LS_Is_Load)
						{
							if ((cpu_Regs_To_Access[cpu_Multi_List_Ptr - 1] == 15) || (cpu_Overwrite_Base_Reg && (cpu_Base_Reg == 15)))
							{
								// if S bit set in the instruction (can only happen in TMB mode) copy SPSR to CPSR
								if (cpu_Multi_S_Bit)
								{
									cpu_Regs[16] = cpu_Regs[17];

									if (cpu_FlagTget()) { cpu_Thumb_Mode = true; }
									else { cpu_Thumb_Mode = false; }

									cpu_Multi_S_Bit = false;
								}

								// is the timing of this correct?
								if (cpu_Thumb_Mode) { cpu_Regs[15] &= 0xFFFFFFFE; }
								else { cpu_Regs[15] &= 0xFFFFFFFC; }

								// Invalidate instruction pipeline
								cpu_Invalidate_Pipeline = true;
								cpu_Seq_Access = false;

								if (cpu_Thumb_Mode) { cpu_Instr_Type = cpu_Internal_Can_Save_TMB; }
								else { cpu_Instr_Type = cpu_Internal_Can_Save_TMB; }
							}
							else
							{
								// if the next cycle is a memory access, one cycle can be saved
								cpu_Instr_Type = cpu_Internal_Can_Save_TMB;

								cpu_Seq_Access = false;
							}
						}
						else
						{
							// stm does not cause the glitch
							cpu_LDM_Glitch_Mode = false;

							if (cpu_Overwrite_Base_Reg && (cpu_Base_Reg == 15))
							{
								cpu_Instr_Type = cpu_Prefetch_Pipeline_Refill_TMB;
								cpu_Seq_Access = false;
							}
							else
							{
								// when writing, there is no last internal cycle, proceed to the next instruction
								// also check for interrupts
								cpu_Instr_TMB_2 = cpu_Instr_TMB_1;
								cpu_Instr_TMB_1 = cpu_Instr_TMB_0;

								if (cpu_IRQ_Input_Use && !cpu_FlagIget()) { cpu_Instr_Type = cpu_Prefetch_IRQ; }
								else { cpu_Decode_TMB(); }

								cpu_Seq_Access = false;
							}
						}
					}
					else
					{
						cpu_Seq_Access = true;
					}

					cpu_Fetch_Cnt = 0;
					cpu_Fetch_Wait = 0;
				}
				break;

			case cpu_Load_Store_CPR_ARM_Spec_Bx:
				// Simulates loads/stores using CP14
				if (cpu_Fetch_Cnt == 0)
				{
					cpu_Fetch_Wait = 1;

					cpu_IRQ_Input_Use = cpu_IRQ_Input;
				}

				cpu_Fetch_Cnt += 1;

				if (cpu_Fetch_Cnt == cpu_Fetch_Wait)
				{
					if (cpu_LS_Is_Load)
					{
						cpu_ALU_Temp_Val = cpu_Last_Bus_Value;

						if (cpu_Temp_Reg_Ptr == 15)
						{
							// update flags instead
							cpu_FlagNset((cpu_ALU_Temp_Val & 0x80000000) == 0x80000000);
							cpu_FlagZset((cpu_ALU_Temp_Val & 0x40000000) == 0x40000000);
							cpu_FlagCset((cpu_ALU_Temp_Val & 0x20000000) == 0x20000000);
							cpu_FlagVset((cpu_ALU_Temp_Val & 0x10000000) == 0x10000000);

							cpu_Instr_Type = cpu_Internal_Can_Save_TMB;
						}
						else
						{
							// if the next cycle is a memory access, one cycle can be saved
							cpu_Regs[cpu_Temp_Reg_Ptr] = cpu_ALU_Temp_Val;
							cpu_Instr_Type = cpu_Internal_Can_Save_TMB;
						}
					}
					else
					{
						// nothing happens except a bus update
						cpu_Last_Bus_Value = cpu_Regs[cpu_Temp_Reg_Ptr];

						// when writing, there is no last internal cycle, proceed to the next instruction
						// also check for interrupts
						cpu_Instr_TMB_2 = cpu_Instr_TMB_1;
						cpu_Instr_TMB_1 = cpu_Instr_TMB_0;

						if (cpu_IRQ_Input_Use && !cpu_FlagIget()) { cpu_Instr_Type = cpu_Prefetch_IRQ; }
						else { cpu_Decode_TMB(); }
					}

					cpu_Seq_Access = false; // sequential access always false after memory access
					cpu_Fetch_Cnt = 0;
					cpu_Fetch_Wait = 0;
				}
				break;

			case cpu_Multiply_ARM_Spec_Bx:
				// Multiplication with possibly early termination
				if (cpu_Fetch_Cnt == 0)
				{
					cpu_Fetch_Wait = Wait_State_Access_16_Instr(cpu_Regs[15], cpu_Seq_Access);

					cpu_IRQ_Input_Use = cpu_IRQ_Input;
				}

				cpu_Fetch_Cnt += 1;

				if (cpu_Fetch_Cnt == cpu_Fetch_Wait)
				{
					cpu_Instr_TMB_0 = Read_Memory_16(cpu_Regs[15]);
					cpu_Regs[15] += 2;

					cpu_Instr_TMB_2 = cpu_Instr_TMB_1;
					cpu_Instr_TMB_1 = cpu_Instr_TMB_0;

					cpu_Instr_Type = cpu_Multiply_Cycles;

					cpu_Fetch_Cnt = 0;
					cpu_Fetch_Wait = 0;

					cpu_Seq_Access = true;
				}
				break;

			case cpu_Prefetch_Swap_ARM_Spec_Bx:
				// First cycle of swap, locks the bus at the end of the cycle
				if (cpu_Fetch_Cnt == 0)
				{
					cpu_Fetch_Wait = Wait_State_Access_16_Instr(cpu_Regs[15], cpu_Seq_Access);

					cpu_IRQ_Input_Use = cpu_IRQ_Input;
				}

				cpu_Fetch_Cnt += 1;

				if (cpu_Fetch_Cnt == cpu_Fetch_Wait)
				{
					cpu_Instr_TMB_0 = Read_Memory_16(cpu_Regs[15]);
					cpu_Regs[15] += 2;

					// adjust for special Bx case
					cpu_Instr_Type = cpu_Next_Load_Store_Type + 20;
					cpu_Seq_Access = false;

					// Lock the bus
					cpu_Swap_Lock = true;

					cpu_Fetch_Cnt = 0;
					cpu_Fetch_Wait = 0;
				}
				break;

			case cpu_Swap_ARM_Spec_Bx:
				// Swap data between registers and memory
				// no intervening memory accesses can occur between the read and the write
				// note that interrupts are checked on the last instruction cycle, handled in cpu_Internal_Can_Save
				if (cpu_Fetch_Cnt == 0)
				{
					// need this here for the 32 bit wait state processor in case VRAM and PALRAM accesses are interrupted
					cpu_LS_Is_Load = !cpu_Swap_Store;

					if ((cpu_Instr_TMB_2 & 0x00400000) == 0x00400000)
					{
						cpu_Fetch_Wait = Wait_State_Access_32(cpu_Base_Reg, cpu_Seq_Access);
					}
					else
					{
						cpu_Fetch_Wait = Wait_State_Access_8(cpu_Base_Reg, cpu_Seq_Access);
					}
				}

				cpu_Fetch_Cnt += 1;

				if (cpu_Fetch_Cnt == cpu_Fetch_Wait)
				{
					if (cpu_Swap_Store)
					{
						if ((cpu_Instr_TMB_2 & 0x00400000) == 0x00400000)
						{
							Write_Memory_8(cpu_Base_Reg, (uint8_t)cpu_Regs[cpu_Temp_Reg_Ptr]);
						}
						else
						{
							Write_Memory_32(cpu_Base_Reg, cpu_Regs[cpu_Temp_Reg_Ptr]);
						}

						cpu_Regs[cpu_Base_Reg_2] = cpu_Temp_Data;

						cpu_Instr_Type = cpu_Internal_Can_Save_TMB;
						cpu_Invalidate_Pipeline = (cpu_Base_Reg_2 == 15);

						// unlock the bus
						cpu_Swap_Lock = false;
					}
					else
					{
						if ((cpu_Instr_TMB_2 & 0x00400000) == 0x00400000)
						{
							cpu_Temp_Data = Read_Memory_8(cpu_Base_Reg);
						}
						else
						{
							// deal with misaligned accesses
							cpu_Temp_Addr = cpu_Base_Reg;

							if ((cpu_Temp_Addr & 3) == 0)
							{
								cpu_Temp_Data = Read_Memory_32(cpu_Temp_Addr);
							}
							else
							{
								cpu_ALU_Temp_Val = Read_Memory_32(cpu_Temp_Addr);

								for (int i = 0; i < (cpu_Temp_Addr & 3); i++)
								{
									cpu_ALU_Temp_Val = (uint32_t)((cpu_ALU_Temp_Val >> 8) | ((cpu_ALU_Temp_Val & 0xFF) << 24));
								}

								cpu_Temp_Data = cpu_ALU_Temp_Val;
							}
						}

						cpu_Swap_Store = true;
					}

					cpu_Fetch_Cnt = 0;
					cpu_Fetch_Wait = 0;

					cpu_Seq_Access = false;
				}
				break;

			case cpu_Prefetch_And_Branch_Ex_ARM_Spec_Bx:
				// Branch from ARM mode to Thumb (possibly)
				// interrupt only if condition failed
				if (cpu_Fetch_Cnt == 0)
				{
					cpu_Fetch_Wait = Wait_State_Access_16_Instr(cpu_Regs[15], cpu_Seq_Access);

					cpu_IRQ_Input_Use = cpu_IRQ_Input;
				}

				cpu_Fetch_Cnt += 1;

				if (cpu_Fetch_Cnt == cpu_Fetch_Wait)
				{
					cpu_Instr_TMB_0 = Read_Memory_16(cpu_Regs[15]);

					if (cpu_Base_Reg_2 == 0xF)
					{
						cpu_Regs[cpu_Base_Reg_2] = cpu_Temp_Reg & 0xFFFFFFFE;
					}
					else
					{
						cpu_Regs[cpu_Base_Reg_2] = cpu_Temp_Reg;
					}

					// MSR and Bx are mixed together and have glitchy behavior when their decodings don't match the data sheet
					// Basically (Mask & 9) = 9 behaves normally for Bx
					// but other combinations behave more like MSR
					if ((cpu_Instr_TMB_2 & 0x90000) == 0x90000)
					{
						// SPSR / CPSR select bit (from MSR decoding) still has an effect
						if ((cpu_Instr_TMB_2 & 0x400000) == 0)
						{
							cpu_FlagTset((cpu_Temp_Reg & 1) == 1);
							cpu_Thumb_Mode = cpu_FlagTget();
						}
						else
						{
							// user and system have no SPSR to write to
							if (((cpu_Regs[16] & 0x1F) == 0x10) || ((cpu_Regs[16] & 0x1F) == 0x1F))
							{
								// unpredictable
							}
							else
							{
								if ((cpu_Temp_Reg & 1) == 1)
								{
									cpu_Regs[17] |= 0x20;
								}
								else
								{
									cpu_Regs[17] &= 0xFFFFFFDF;
								}
							}
						}
					}
					else
					{
						if ((cpu_Instr_TMB_2 & 0x80000) == 0x80000)
						{
							// SPSR / CPSR select bit (from MSR decoding) still has an effect
							if ((cpu_Instr_TMB_2 & 0x400000) == 0)
							{
								cpu_Regs[16] = (cpu_Regs[16] & 0xFFFFFFF) | (cpu_Temp_Reg & 0xF0000000);
							}
							else
							{
								// user and system have no SPSR to write to
								if (((cpu_Regs[16] & 0x1F) == 0x10) || ((cpu_Regs[16] & 0x1F) == 0x1F))
								{
									// unpredictable
								}
								else
								{
									cpu_Regs[17] = (cpu_Regs[17] & 0xFFFFFFF) | (cpu_Temp_Reg & 0xF0000000);
								}
							}
						}
						else if ((cpu_Instr_TMB_2 & 0x10000) == 0x10000)
						{
							// SPSR / CPSR select bit (from MSR decoding) still has an effect
							if ((cpu_Instr_TMB_2 & 0x400000) == 0)
							{
								cpu_Swap_Regs(((cpu_Temp_Reg & 0xF) | 0x10), false, false);
								cpu_Regs[16] = (cpu_Regs[16] & 0xFFFFFF10) | (cpu_Temp_Reg & 0xEF);

								// this can also effect thumb mode
								cpu_Thumb_Mode = cpu_FlagTget();
							}
							else
							{
								// user and system have no SPSR to write to
								if (((cpu_Regs[16] & 0x1F) == 0x10) || ((cpu_Regs[16] & 0x1F) == 0x1F))
								{
									// unpredictable
								}
								else
								{
									cpu_Regs[17] = (cpu_Regs[17] & 0xFFFFFF10) | (cpu_Temp_Reg & 0xEF);
								}
							}
						}
					}

					// Invalidate instruction pipeline
					if (cpu_Thumb_Mode)
					{
						if (cpu_Base_Reg_2 == 0xF)
						{
							cpu_Instr_Type = cpu_Prefetch_Pipeline_Refill_TMB;
							cpu_Seq_Access = false;
						}
						else
						{
							// special case, don't invalidate instruction pipeline, run next instruction in TMB mode
							// then switch to thumb mode, (if this is our first round through)
							cpu_Regs[15] += 2;

							cpu_Instr_TMB_2 = cpu_Instr_TMB_1;
							cpu_Instr_TMB_1 = cpu_Instr_TMB_0;

							// Can we IRQ in this case?
							if (cpu_IRQ_Input_Use && !cpu_FlagI_Old) { cpu_Instr_Type = cpu_Prefetch_IRQ; }
							else { cpu_Decode_TMB(); }

							cpu_Seq_Access = true;
						}
					}
					else
					{
						if (cpu_Base_Reg_2 == 0xF)
						{
							cpu_Instr_Type = cpu_Prefetch_Pipeline_Refill_TMB;
							cpu_Seq_Access = false;
						}
						else
						{
							cpu_Regs[15] += 2;

							cpu_Instr_TMB_2 = cpu_Instr_TMB_1;
							cpu_Instr_TMB_1 = cpu_Instr_TMB_0;

							// Can we IRQ in this case?
							if (cpu_IRQ_Input_Use && !cpu_FlagI_Old) { cpu_Instr_Type = cpu_Prefetch_IRQ; }
							else { cpu_Decode_TMB(); }

							cpu_Seq_Access = true;
						}
					}

					cpu_Fetch_Cnt = 0;
					cpu_Fetch_Wait = 0;
				}
				break;
		}
	}
}