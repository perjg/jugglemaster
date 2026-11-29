import { clsx, type ClassValue } from "clsx";
import { twMerge } from "tailwind-merge";
import type { MouseEvent } from "react";

export function cn(...inputs: ClassValue[]) {
  return twMerge(clsx(inputs));
}


/** Hover handler that shows an element's whole text as its tooltip while it is cut short. */
export function titleIfTruncated(e: MouseEvent<HTMLElement>) {
  const el = e.currentTarget;
  const text = el instanceof HTMLInputElement ? el.value : el.textContent;
  el.title = el.scrollWidth > el.clientWidth ? text : "";
}
