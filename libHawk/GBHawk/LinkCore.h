#ifndef LINKCORE_H
#define LINKCORE_H

#pragma once

#include <iostream>
#include <cstdint>
#include <iomanip>
#include <string>
#include <cstring>

#include "Core.h"

#include "../Common/Savestate.h"

//Message_String = "Complete: " + to_string(ser_GBP_Transfer_Count) + " " + to_string(ser_Data_0 & 0xFF) + " " + to_string(CycleCount);

//MessageCallback(Message_String.length());

using namespace std;

namespace GBHawk
{
	class GBLinkCore
	{
	public:
		GBLinkCore(uint32_t num_roms)
		{
			GBL = new GBCore[num_roms];
			Num_ROMs = num_roms;
			MessageCallback = nullptr;

			for (int i = 0; i < Num_ROMs; i++)
			{
				GBL[i].GB.ext_num = 0;
				GBL[i].GB.System_Reset();
			}

			Link_Reset();
		};

		GBCore* GBL;
		uint32_t Num_ROMs;

		string Message_String = "";

		void (*MessageCallback)(int);

		bool AB_Connected;
		bool BC_Connected;
		bool CD_Connected;
		bool AD_Connected;
		bool AC_Connected;
		bool BD_Connected;
		bool X4_Connected;

		uint8_t LP1, LP2, LP3, LP4;

		// 4 player adapter variables
		bool is_pinging;
		bool delay_phase;
		bool delay_phase_2;
		bool is_transmitting;
		bool buffering_bytes;
		bool pre_transmit;

		uint8_t temp1_rec, temp2_rec, temp3_rec, temp4_rec;

		uint32_t x4_clock;
		uint32_t ping_byte;
		uint32_t bit_count;
		uint32_t transmitting_cnt;
		uint32_t transmit_speed;
		uint32_t num_bytes_transmit;
		uint32_t transmit_byte;
		uint32_t buffer_parity_send;
		uint32_t buffer_parity_receive;

		uint8_t status_byte[4] = { };
		uint8_t received_byte[16] = { };
		uint8_t x4_buffer[0x400 * 2] = { };

		void Load_BIOS(uint8_t* bios, uint32_t console_num)
		{
			if (console_num < Num_ROMs)
			{
				GBL[console_num].Load_BIOS(bios);
			}
		}

		void Load_ROM(uint8_t* ext_rom, uint32_t ext_rom_size, uint32_t mapper, uint32_t console_num)
		{
			if (console_num < Num_ROMs)
			{
				GBL[console_num].Load_ROM(ext_rom, ext_rom_size, mapper);
			}
		}

		void Set_RTC(int32_t val, uint32_t param, uint32_t console_num)
		{
			if (console_num < Num_ROMs)
			{
				GBL[console_num].Set_RTC(val, param);
			}
		}

		void Create_SRAM(uint8_t* ext_sram, uint32_t ext_sram_size, uint32_t console_num)
		{
			if (console_num < Num_ROMs)
			{
				GBL[console_num].Create_SRAM(ext_sram, ext_sram_size);
			}
		}

		void Load_SRAM(uint8_t* ext_sram, uint32_t ext_sram_size, uint32_t console_num)
		{
			if (console_num < Num_ROMs)
			{
				std::memcpy(GBL[console_num].GB.Cart_RAM, ext_sram, ext_sram_size);
			}
		}

		void Set_Palette(bool palette, uint32_t console_num)
		{
			if (console_num < Num_ROMs)
			{
				GBL[console_num].Set_Palette(palette);
			}
		}

		void Sync_Domain_VBL(bool on_vbl, uint32_t console_num)
		{
			if (console_num < Num_ROMs)
			{
				GBL[console_num].Sync_Domain_VBL(on_vbl);
			}
		}

		void Link_Reset()
		{
			AB_Connected = false;
			BC_Connected = false;
			CD_Connected = false;
			AD_Connected = false;
			AC_Connected = false;
			BD_Connected = false;
			X4_Connected = false;

			LP1 = LP2 = LP3 = LP4 = 0;

			is_pinging = false;
			delay_phase = false;
			delay_phase_2 = false;
			is_transmitting = false;
			buffering_bytes = false;	
			pre_transmit = false;

			temp1_rec = temp2_rec = temp3_rec = temp4_rec = 0;

			buffer_parity_send = 0;
			buffer_parity_receive = 0x400;
			x4_clock = 0x800;
			ping_byte = 0;
			bit_count = 7;
			transmitting_cnt = 0;
			transmit_speed = 0;
			num_bytes_transmit = 0;
			transmit_byte = 0;

			for (int i = 0; i <4; i++)
			{
				status_byte[i] = i+1;
			}

			for (int i = 0; i < 16; i++)
			{
				received_byte[i] = 0;
			}

			for (int i = 0; i < 0x800; i++)
			{
				x4_buffer[i] = 0;
			}
		}

		void Hard_Reset()
		{
			Link_Reset();
			
			for (int i = 0; i < Num_ROMs; i++)
			{
				GBL[i].Hard_Reset();
			}
		}

		bool FrameAdvance(uint8_t* ctrls, uint16_t* accxs, uint16_t* accys, bool* renders, bool* sounds, bool* resets)
		{
			for (int i = 0; i < Num_ROMs; i++)
			{
				GBL[i].GB.New_Controller = ctrls[i];
				GBL[i].GB.New_Acc_X = accxs[i];
				GBL[i].GB.New_Acc_Y = accys[i];

				GBL[i].GB.snd_Master_Clock = 0;

				GBL[i].GB.num_samples_L = 0;
				GBL[i].GB.num_samples_R = 0;

				GBL[i].GB.Is_Lag = true;

				GBL[i].GB.VBlank_Rise = false;

				if (resets[i]) { GBL[i].Hard_Reset(); }

				GBL[i].GB.Frame_Cycle = 0;
			}

			// do a full frame of cycles for all consoles
			for (int i = 0; i < 70224; i++)
			{
				for (int i = 0; i < Num_ROMs; i++)
				{
					GBL[i].GB.Single_Step();
					GBL[i].GB.Frame_Cycle += 1;
				}

				if (Num_ROMs < 4)
				{
					Linking_2_3_x();
				}
				else
				{
					if (X4_Connected)
					{
						Linking4x();
					}
					else
					{
						Linking2x2();
					}
				}
			}

			for (int i = 0; i < Num_ROMs; i++)
			{
				if (GBL[i].GB.clear_screen)
				{
					GBL[i].GB.clear_screen_func();
				}
			}

			return false;
		}

		void Linking_2_3_x()
		{
			if (AB_Connected || BC_Connected || AC_Connected)
			{
				// the signal to shift out a bit is when serial_clock = 1
				if (GBL[LP1].GB.ser_External_tick)
				{
					GBL[LP1].GB.ser_Going_Out = (uint8_t)(GBL[LP1].GB.ser_Data >> 7);

					if (GBL[LP2].GB.ser_Enable && (GBL[LP2].GB.ser_Clk_Rate == -1))
					{
						GBL[LP2].GB.ser_Clock = 1;
						
						GBL[LP2].GB.ser_Going_Out = (uint8_t)(GBL[LP2].GB.ser_Data >> 7);

						GBL[LP2].GB.ser_Coming_In = GBL[LP1].GB.ser_Going_Out;
					}

					GBL[LP1].GB.ser_Coming_In = GBL[LP2].GB.ser_Going_Out;

					GBL[LP1].GB.ser_External_tick = false;
				}

				if (GBL[LP2].GB.ser_External_tick)
				{
					GBL[LP2].GB.ser_Going_Out = (uint8_t)(GBL[LP2].GB.ser_Data >> 7);

					if (GBL[LP1].GB.ser_Enable && (GBL[LP1].GB.ser_Clk_Rate == -1))
					{
						GBL[LP1].GB.ser_Clock = 1;
						
						GBL[LP1].GB.ser_Going_Out = (uint8_t)(GBL[LP1].GB.ser_Data >> 7);

						GBL[LP1].GB.ser_Coming_In = GBL[LP2].GB.ser_Going_Out;
					}

					GBL[LP2].GB.ser_Coming_In = GBL[LP1].GB.ser_Going_Out;

					GBL[LP2].GB.ser_External_tick = false;
				}
			}
		}

		void Linking2x2()
		{
			if (AB_Connected || AC_Connected || AD_Connected)
			{
				// the signal to shift out a bit is when serial_clock = 1
				if (GBL[LP1].GB.ser_External_tick)
				{
					GBL[LP1].GB.ser_Going_Out = (uint8_t)(GBL[LP1].GB.ser_Data >> 7);

					if (GBL[LP2].GB.ser_Enable && (GBL[LP2].GB.ser_Clk_Rate == -1))
					{
						GBL[LP2].GB.ser_Clock = 1;
						
						GBL[LP2].GB.ser_Going_Out = (uint8_t)(GBL[LP2].GB.ser_Data >> 7);

						GBL[LP2].GB.ser_Coming_In = GBL[LP1].GB.ser_Going_Out;
					}

					GBL[LP1].GB.ser_Coming_In = GBL[LP2].GB.ser_Going_Out;

					GBL[LP1].GB.ser_External_tick = false;
				}

				if (GBL[LP2].GB.ser_External_tick)
				{
					GBL[LP2].GB.ser_Going_Out = (uint8_t)(GBL[LP2].GB.ser_Data >> 7);

					if (GBL[LP1].GB.ser_Enable && (GBL[LP1].GB.ser_Clk_Rate == -1))
					{
						GBL[LP1].GB.ser_Clock = 1;
						
						GBL[LP1].GB.ser_Going_Out = (uint8_t)(GBL[LP1].GB.ser_Data >> 7);

						GBL[LP1].GB.ser_Coming_In = GBL[LP2].GB.ser_Going_Out;
					}

					GBL[LP2].GB.ser_Coming_In = GBL[LP1].GB.ser_Going_Out;

					GBL[LP2].GB.ser_External_tick = false;
				}

				if (GBL[LP3].GB.ser_External_tick)
				{
					GBL[LP3].GB.ser_Going_Out = (uint8_t)(GBL[LP3].GB.ser_Data >> 7);

					if (GBL[LP4].GB.ser_Enable && (GBL[LP4].GB.ser_Clk_Rate == -1))
					{
						GBL[LP4].GB.ser_Clock = 1;
						
						GBL[LP4].GB.ser_Going_Out = (uint8_t)(GBL[LP4].GB.ser_Data >> 7);

						GBL[LP4].GB.ser_Coming_In = GBL[LP3].GB.ser_Going_Out;
					}

					GBL[LP3].GB.ser_Coming_In = GBL[LP4].GB.ser_Going_Out;

					GBL[LP3].GB.ser_External_tick = false;
				}

				if (GBL[LP4].GB.ser_External_tick)
				{
					GBL[LP4].GB.ser_Going_Out = (uint8_t)(GBL[LP4].GB.ser_Data >> 7);

					if (GBL[LP3].GB.ser_Enable && (GBL[LP3].GB.ser_Clk_Rate == -1))
					{
						GBL[LP3].GB.ser_Clock = 1;
						
						GBL[LP3].GB.ser_Going_Out = (uint8_t)(GBL[LP3].GB.ser_Data >> 7);

						GBL[LP3].GB.ser_Coming_In = GBL[LP4].GB.ser_Going_Out;
					}

					GBL[LP4].GB.ser_Coming_In = GBL[LP3].GB.ser_Going_Out;

					GBL[LP4].GB.ser_External_tick = false;
				}
			}
		}

		void Linking4x()
		{
			x4_clock--;

			if (x4_clock == 0)
			{
				if (is_transmitting)
				{
					// send and receive data simulatnaeously from the gameboys
					for (int i = 0; i < 4; i++)
					{
						if ((GBL[i].GB.ser_Clk_Rate == -1) && Bit_Test(GBL[i].GB.ser_Control, 7))
						{
							GBL[i].GB.ser_Clock = 1;
							GBL[i].GB.ser_Going_Out = (uint8_t)(GBL[i].GB.ser_Data >> 7);
							GBL[i].GB.ser_Coming_In = (uint8_t)((x4_buffer[buffer_parity_send + transmitting_cnt] >> bit_count) & 1);
						}

						if (transmitting_cnt < num_bytes_transmit)
						{
							x4_buffer[buffer_parity_receive + num_bytes_transmit * i + transmitting_cnt] |= (uint8_t)(GBL[i].GB.ser_Going_Out << bit_count);
						}
					}

					bit_count--;

					if (bit_count == -1)
					{
						bit_count = 7;

						transmitting_cnt++;

						x4_clock = 512 + transmit_speed * 6;

						if (transmitting_cnt == num_bytes_transmit * 4)
						{
							transmitting_cnt = 0;

							if (buffer_parity_send == 0)
							{
								buffer_parity_send = 0x400;
							}
							else
							{
								buffer_parity_send = 0;
							}

							if (buffer_parity_receive == 0)
							{
								buffer_parity_receive = 0x400;
							}
							else
							{
								buffer_parity_receive = 0;
							}
						}
					}
				}
				else if (is_pinging)
				{
					// the next 3 bytes are the status byte (which may be updated in between each transfer)
					for (int i = 0; i < 4; i++)
					{
						if ((GBL[i].GB.ser_Clk_Rate == -1) && Bit_Test(GBL[i].GB.ser_Control, 7))
						{
							if (i == 0)
							{
								Message_String = "P1: " + to_string(GBL[0].GB.ser_Bits) + " link: " + to_string(bit_count);

								MessageCallback(Message_String.length());
							}
							
							GBL[i].GB.ser_Clock = 1;
							GBL[i].GB.ser_Going_Out = (uint8_t)(GBL[i].GB.ser_Data >> 7);
							if (ping_byte == 0)
							{
								GBL[i].GB.ser_Coming_In = (uint8_t)((0xFE >> bit_count) & 1);
							}
							else
							{
								GBL[i].GB.ser_Coming_In = (uint8_t)((status_byte[i] >> bit_count) & 1);
							}
						}

						received_byte[i*4 + ping_byte] |= (uint8_t)(GBL[i].GB.ser_Going_Out << bit_count);
					}

					bit_count--;

					if (bit_count == -1)
					{
						bit_count = 7;
							
						ping_byte++;

						x4_clock = 0x1600;
						delay_phase = true;
						is_pinging = false;

						if (ping_byte == 4)
						{
							ping_byte = 0;

							// update the status bytes depending on valid connections
							for (int i = 0; i < 4; i++)
							{
								if ((received_byte[i * 4+ 1] == 0x88) && (received_byte[i * 4 + 2] == 0x88))
								{
									status_byte[0] |= (1 << (4 + i));
									status_byte[1] |= (1 << (4 + i));
									status_byte[2] |= (1 << (4 + i));
									status_byte[3] |= (1 << (4 + i));

									if (i == 0)
									{
										// take the transmission phase variables from player 1
										transmit_speed = received_byte[3];
										num_bytes_transmit = received_byte[0];
									}
								}
							}

							Message_String = "Ping: " + to_string(status_byte[0]) + " " + to_string(received_byte[0])
								+ " " + to_string(received_byte[1]) + " " + to_string(received_byte[2]) + " " + to_string(received_byte[3]);

							MessageCallback(Message_String.length());

							// if at least 3 AA's sent, change to next phase
							uint32_t AA_count = 0;
							for (int i = 0; i < 4; i++)
							{
								if (received_byte[i] == 0xAA)
								{
									AA_count += 1;
								}
							}

							// if player 1 sent a sequence of AA's, then enter pre-transmission phase 
							if (AA_count >= 3)
							{
								is_pinging = false;
								delay_phase = false;
								pre_transmit = true;

								Message_String = "pre-transmit: ";

								MessageCallback(Message_String.length());
							}
							else
							{
								// otherwise delay a bit to give consoles a chance to sync up and start a new sequence
								is_pinging = false;
								delay_phase = true;
								x4_clock = 0xBF00 + 0x1000 * (transmit_speed & 0xF);
							}

							// discard old bytes
							for (int i = 0; i < 16; i++)
							{
								received_byte[i] = 0;
							}
						}
					}
					else
					{
						x4_clock = 0x40;
					}
				}
				else if (pre_transmit)
				{
					// send a sequence of 4 CC's signaling the start of transmission phase
					for (int i = 0; i < 4; i++)
					{
						if ((GBL[i].GB.ser_Clk_Rate == -1) && Bit_Test(GBL[i].GB.ser_Control, 7))
						{
							GBL[i].GB.ser_Clock = 1;
							GBL[i].GB.ser_Going_Out = (uint8_t)(GBL[i].GB.ser_Data >> 7);
							GBL[i].GB.ser_Coming_In = (uint8_t)((0xCC >> bit_count) & 1);
						}

						received_byte[i * 4 + ping_byte] |= (uint8_t)(GBL[i].GB.ser_Going_Out << bit_count);
					}

					bit_count--;

					if (bit_count == -1)
					{
						bit_count = 7;

						ping_byte++;

						x4_clock = 0x1600;
						delay_phase_2 = true;
						pre_transmit = false;

						if (ping_byte == 4)
						{
							ping_byte = 0;

							pre_transmit = false;
							delay_phase = false;
							is_transmitting = true;
							buffering_bytes = true;
							buffer_parity_send = 0;
							buffer_parity_receive = 0x400;

							transmitting_cnt = 0;

							// fastest speed is 0x200, slowest is 0x800, not sure exactly how this translates to the written value
							// lets guess for now
							x4_clock = 512 + transmit_speed * 6;

							Message_String = "start transmit: ";

							MessageCallback(Message_String.length());
						}
					}
					else
					{
						x4_clock = 0x40;
					}
				}
				else if (delay_phase)
				{
					// start a new ping
					x4_clock = 0x40;
					is_pinging = true;
					delay_phase = false;
				}
				else if (delay_phase_2)
				{
					// start a new ping
					x4_clock = 0x40;
					pre_transmit = true;
					delay_phase_2 = false;
				}
			}
		}

		void Change_Linking(bool link_status, uint32_t link_type)
		{
			if (link_type == 0)
			{
				// 2 player linking
				AB_Connected = link_status;

				if (AB_Connected)
				{
					LP1 = 0;
					LP2 = 1;

					GBL[LP1].GB.ext_num = 1;
					GBL[LP2].GB.ext_num = 2;
				}
				else
				{
					GBL[0].GB.ext_num = 0;
					GBL[1].GB.ext_num = 0;
				}
			}
			else if (link_type == 1)
			{
				// 3 or 4 player disconnect all connections
				AB_Connected = false;
				BC_Connected = false;
				CD_Connected = false;
				AD_Connected = false;
				AC_Connected = false;
				BD_Connected = false;
				X4_Connected = false;

				is_pinging = false;
				is_transmitting = false;

				LP1 = LP2 = LP3 = LP4 = 0;

				GBL[0].GB.ext_num = 0;
				GBL[1].GB.ext_num = 0;
				GBL[2].GB.ext_num = 0;
				GBL[3].GB.ext_num = 0;
			}
			else if (link_type == 2)
			{
				// 3 player set AB
				AB_Connected = true;

				LP1 = 0;
				LP2 = 1;

				GBL[LP1].GB.ext_num = 1;
				GBL[LP2].GB.ext_num = 2;
			}
			else if (link_type == 3)
			{
				// 3 player set BC
				BC_Connected = true;

				LP1 = 1;
				LP2 = 2;

				GBL[LP1].GB.ext_num = 1;
				GBL[LP2].GB.ext_num = 2;
			}
			else if (link_type == 4)
			{
				// 3 player set AC
				AC_Connected = true;

				LP1 = 0;
				LP2 = 2;

				GBL[LP1].GB.ext_num = 1;
				GBL[LP2].GB.ext_num = 2;
			}
			else if (link_type == 5)
			{
				// 4 player set AB, CD
				AB_Connected = true;
				CD_Connected = true;

				LP1 = 0;
				LP2 = 1;
				LP3 = 2;
				LP4 = 3;

				GBL[LP1].GB.ext_num = 1;
				GBL[LP2].GB.ext_num = 2;
				GBL[LP3].GB.ext_num = 3;
				GBL[LP4].GB.ext_num = 4;
			}
			else if (link_type == 6)
			{
				// 4 player set AC, BD
				BD_Connected = true;
				AC_Connected = true;

				LP1 = 0;
				LP2 = 2;
				LP3 = 1;
				LP4 = 3;

				GBL[LP1].GB.ext_num = 1;
				GBL[LP2].GB.ext_num = 2;
				GBL[LP3].GB.ext_num = 3;
				GBL[LP4].GB.ext_num = 4;
			}
			else if (link_type == 7)
			{
				// 4 player set AD, BC
				AD_Connected = true;
				BC_Connected = true;

				LP1 = 0;
				LP2 = 3;
				LP3 = 1;
				LP4 = 2;

				GBL[LP1].GB.ext_num = 1;
				GBL[LP2].GB.ext_num = 2;
				GBL[LP3].GB.ext_num = 3;
				GBL[LP4].GB.ext_num = 4;
			}
			else if (link_type == 8)
			{
				// 4 player set 4x
				X4_Connected = true;
				is_pinging = true;
				delay_phase = false;
				delay_phase_2 = false;
				is_transmitting = false;
				pre_transmit = false;
				x4_clock = 0x40;
				bit_count = 7;
				ping_byte = 0;

				GBL[LP1].GB.ext_num = 1;
				GBL[LP2].GB.ext_num = 2;
				GBL[LP3].GB.ext_num = 3;
				GBL[LP4].GB.ext_num = 4;
			}
		}

		void GetVideo(uint32_t* dest, uint32_t num)
		{
			if (num < Num_ROMs)
			{
				GBL[num].GetVideo(dest);
			}	
		}

		uint32_t GetAudio(int32_t* dest_L_0, int32_t* n_samp_L_0, int32_t* dest_R_0, int32_t* n_samp_R_0,
						  int32_t* dest_L_1, int32_t* n_samp_L_1, int32_t* dest_R_1, int32_t* n_samp_R_1, bool* enables)
		{
			uint32_t counts = 0;
			uint32_t one_en = 5;
			uint32_t two_en = 5;

			uint32_t clock = 0;

			for (int i = 0; i < Num_ROMs; i++)
			{
				if (enables[i])
				{
					counts += 1;

					if ((one_en != 5) && (two_en == 5))
					{
						two_en = (uint32_t)i;
					}
					
					if (one_en == 5)
					{
						one_en = (uint32_t)i;
					}
				}
			}
			
			if (counts == 1)
			{
				// only one system audio enables, send to both left and right channel
				return GBL[one_en].GetAudio(dest_L_0, n_samp_L_0, dest_R_0, n_samp_R_0);
			}

			if (counts == 2)
			{
				// send left audio to console 1, right to console 2
				GBL[one_en].GetAudio(dest_L_0, n_samp_L_0, dest_R_0, n_samp_R_0);

				return GBL[two_en].GetAudio(dest_L_1, n_samp_L_1, dest_R_1, n_samp_R_1);
			}

			return 0;
		}

	#pragma region State Save / Load

		void SaveState(uint8_t* saver)
		{
			saver = bool_saver(AB_Connected, saver);
			saver = bool_saver(BC_Connected, saver);
			saver = bool_saver(CD_Connected, saver);
			saver = bool_saver(AD_Connected, saver);
			saver = bool_saver(AC_Connected, saver);
			saver = bool_saver(BD_Connected, saver);
			saver = bool_saver(X4_Connected, saver);

			saver = byte_saver(LP1, saver);
			saver = byte_saver(LP2, saver);
			saver = byte_saver(LP3, saver);
			saver = byte_saver(LP4, saver);

			saver = bool_saver(is_pinging, saver);
			saver = bool_saver(delay_phase, saver);
			saver = bool_saver(delay_phase_2, saver);
			saver = bool_saver(is_transmitting, saver);
			saver = bool_saver(buffering_bytes, saver);
			saver = bool_saver(pre_transmit, saver);

			saver = byte_saver(temp1_rec, saver);
			saver = byte_saver(temp2_rec, saver);
			saver = byte_saver(temp3_rec, saver);
			saver = byte_saver(temp4_rec, saver);

			saver = int_saver(x4_clock, saver);
			saver = int_saver(ping_byte, saver);
			saver = int_saver(bit_count, saver);
			saver = int_saver(transmitting_cnt, saver);
			saver = int_saver(transmit_speed, saver);
			saver = int_saver(num_bytes_transmit, saver);
			saver = int_saver(transmit_byte, saver);
			saver = int_saver(buffer_parity_send, saver);
			saver = int_saver(buffer_parity_receive, saver);

			saver = byte_array_saver(status_byte, saver, 4);
			saver = byte_array_saver(received_byte, saver, 16);
			saver = byte_array_saver(x4_buffer, saver, 0x800);

			for (int i = 0; i < Num_ROMs; i++)
			{
				saver = GBL[i].SaveState(saver);
			}
		}

		void LoadState(uint8_t* loader)
		{
			loader = bool_loader(&AB_Connected, loader);
			loader = bool_loader(&BC_Connected, loader);
			loader = bool_loader(&CD_Connected, loader);
			loader = bool_loader(&AD_Connected, loader);
			loader = bool_loader(&AC_Connected, loader);
			loader = bool_loader(&BD_Connected, loader);
			loader = bool_loader(&X4_Connected, loader);

			loader = byte_loader(&LP1, loader);
			loader = byte_loader(&LP2, loader);
			loader = byte_loader(&LP3, loader);
			loader = byte_loader(&LP4, loader);

			loader = bool_loader(&is_pinging, loader);
			loader = bool_loader(&delay_phase, loader);
			loader = bool_loader(&delay_phase_2, loader);
			loader = bool_loader(&is_transmitting, loader);
			loader = bool_loader(&buffering_bytes, loader);
			loader = bool_loader(&pre_transmit, loader);

			loader = byte_loader(&temp1_rec, loader);
			loader = byte_loader(&temp2_rec, loader);
			loader = byte_loader(&temp3_rec, loader);
			loader = byte_loader(&temp4_rec, loader);

			loader = int_loader(&x4_clock, loader);
			loader = int_loader(&ping_byte, loader);
			loader = int_loader(&bit_count, loader);
			loader = int_loader(&transmitting_cnt, loader);
			loader = int_loader(&transmit_speed, loader);
			loader = int_loader(&num_bytes_transmit, loader);
			loader = int_loader(&transmit_byte, loader);
			loader = int_loader(&buffer_parity_send, loader);
			loader = int_loader(&buffer_parity_receive, loader);

			loader = byte_array_loader(status_byte, loader, 4);
			loader = byte_array_loader(received_byte, loader, 16);
			loader = byte_array_loader(x4_buffer, loader, 0x800);

			for (int i = 0; i < Num_ROMs; i++)
			{
				loader = GBL[i].LoadState(loader);
			}
		}

	#pragma endregion

	#pragma region Memory Domain Functions

		uint8_t GetSysBus(uint32_t addr, uint32_t console_num)
		{
			if (console_num < Num_ROMs)
			{
				return GBL[console_num].GetSysBus(addr);
			}
			return 0;
		}

		uint8_t GetVRAM(uint32_t addr, bool vbl_sync, uint32_t console_num)
		{
			if (console_num < Num_ROMs)
			{
				return GBL[console_num].GetVRAM(addr, vbl_sync);
			}
			return 0;
		}

		uint8_t GetRAM(uint32_t addr, bool vbl_sync, uint32_t console_num)
		{
			if (console_num < Num_ROMs)
			{
				return GBL[console_num].GetRAM(addr, vbl_sync);
			}
			return 0;
		}

		uint8_t GetHRAM(uint32_t addr, bool vbl_sync, uint32_t console_num)
		{
			if (console_num < Num_ROMs)
			{
				return GBL[console_num].GetHRAM(addr, vbl_sync);
			}
			return 0;
		}

		uint8_t GetOAM(uint32_t addr, bool vbl_sync, uint32_t console_num)
		{
			if (console_num < Num_ROMs)
			{
				return GBL[console_num].GetOAM(addr, vbl_sync);
			}
			return 0;
		}

		uint8_t GetRegisters(uint32_t addr, uint32_t console_num)
		{
			if (console_num < Num_ROMs)
			{
				return GBL[console_num].GetRegisters(addr);
			}
			return 0;
		}

		uint8_t GetSRAM(uint32_t addr, bool vbl_sync, uint32_t console_num)
		{
			if (console_num < Num_ROMs)
			{
				return GBL[console_num].GetSRAM(addr, vbl_sync);
			}

			return 0;
		}

	#pragma endregion

	#pragma region Tracer

		void SetTraceCallback(void (*callback)(int), uint32_t num)
		{
			if (num < Num_ROMs)
			{
				GBL[num].GB.TraceCallback = callback;
			}

			for (int i = 0; i < Num_ROMs; i++)
			{
				if (i != num)
				{
					GBL[i].GB.TraceCallback = nullptr;
				}
			}	
		}

		int GetHeaderLength()
		{
			return 105 + 1;
		}

		int GetDisasmLength()
		{
			return 42 + 1;
		}

		int GetRegStringLength()
		{
			return 103 + 1;
		}

		void GetHeader(char* h, int l)
		{
			std::memcpy(h, GBL[0].GB.TraceHeader, l);
		}

		// the copy length l must be supplied ahead of time from GetRegStrngLength
		void GetRegisterState(char* r, int t, int l, uint32_t num)
		{
			if (num < Num_ROMs)
			{
				GBL[num].GetRegisterState(r, t, l);
			}
		}

		// the copy length l must be supplied ahead of time from GetDisasmLength
		void GetDisassembly(char* d, int t, int l, uint32_t num)
		{
			if (num < Num_ROMs)
			{
				GBL[num].GetDisassembly(d, t, l);
			}
		}

	#pragma endregion

		void SetMessageCallback(void (*callback)(int))
		{
			MessageCallback = callback;
		}

		void GetMessage(char* d)
		{
			std::memcpy(d, Message_String.c_str(), Message_String.length() + 1);
		}

	};
}

#endif

